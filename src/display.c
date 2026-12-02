/*
 * display.c  (Pico only)
 *
 * TFT display layer on the ST7735 (pico-st7735 library, SPI1). The top of
 * the screen shows the unfolded cube from cube.h; the bottom holds one or
 * two lines of text for the current screen.
 */
#include "display.h"

#include <stdbool.h>
#include <stdio.h>

#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "ST7735_TFT.h"
#include "hw.h"

/* Top-left square of each face on the map, in sticker-string order
 * (U R F D L B), as {row, column}. Matches the layout drawn in cube.h. */
static const uint8_t FACE_ORIGIN[NUM_FACES][2] = {
    {0, 3},     /* U */
    {3, 6},     /* R */
    {3, 3},     /* F */
    {6, 3},     /* D */
    {3, 0},     /* L */
    {3, 9}      /* B */
};

static const char FACE_LETTERS[NUM_FACES + 1] = "URFDLB";

/* Sticker the cursor outline was last drawn around. */
static uint8_t last_cursor = NUM_STICKERS;

static uint8_t cell_x(uint8_t col) { return (uint8_t)(col * (STICKER_SIZE + 1) + MAP_OFFSET_X); }
static uint8_t cell_y(uint8_t row) { return (uint8_t)(row * (STICKER_SIZE + 1) + MAP_OFFSET_Y); }

/* Face letter for each StickerColor, so display_stickers_to_map() can take
 * the app's colours (white U, red R, green F, yellow D, orange L, blue B). */
static const char COLOR_LETTER[NUM_COLORS] = {
    'U',    /* COLOR_WHITE  */
    'D',    /* COLOR_YELLOW */
    'R',    /* COLOR_RED    */
    'L',    /* COLOR_ORANGE */
    'F',    /* COLOR_GREEN  */
    'B'     /* COLOR_BLUE   */
};

static void colors_to_letters(const uint8_t stickers[NUM_STICKERS], char letters[NUM_STICKERS + 1])
{
    for (uint8_t i = 0; i < NUM_STICKERS; i++) {
        letters[i] = stickers[i] < NUM_COLORS ? COLOR_LETTER[stickers[i]] : '?';
    }
    letters[NUM_STICKERS] = '\0';
}

void display_stickers_to_map(const char stickers[NUM_STICKERS + 1], uint16_t map[MAP_HEIGHT][MAP_WIDTH])
{
    // Blank map to make filling of the array easier
    const uint8_t blankMap[MAP_HEIGHT][MAP_WIDTH] = {
    {0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0}
    };

    // Squares with no sticker stay black
    for (int8_t y = 0; y < MAP_HEIGHT; y++) {
        for (int8_t x = 0; x < MAP_WIDTH; x++) {
            map[y][x] = 0;
        }
    }

    uint8_t stickerIndex = 0;
    // Outer loop goes one face at a time in sticker-string order (U R F D L B)
    for (int8_t face = 0; face < NUM_FACES; face++) {
        int8_t facey = FACE_ORIGIN[face][0] / 3;
        int8_t facex = FACE_ORIGIN[face][1] / 3;

        // Inner two loops go through all 9 squares of each face, row by row
        for (int8_t y = 0; y < FACE_LENGTH; y++) {
            for (int8_t x = 0; x < FACE_LENGTH; x++) {
                uint16_t *location = &map[(facey * 3) + y][(facex * 3) + x];
                if (blankMap[(facey * 3) + y][(facex * 3) + x] == 0) {
                    *location = 0;
                }
                else if (blankMap[(facey * 3) + y][(facex * 3) + x] == 1) {
                    if (stickers[stickerIndex] == 'U') {
                        *location = ST7735_WHITE;
                    }
                    else if (stickers[stickerIndex] == 'R') {
                        *location = ST7735_RED;
                    }
                    else if (stickers[stickerIndex] == 'F') {
                        *location = ST7735_GREEN;
                    }
                    else if (stickers[stickerIndex] == 'D') {
                        *location = ST7735_YELLOW;
                    }
                    else if (stickers[stickerIndex] == 'L') {
                        *location = ST7735_ORANGE;
                    }
                    else if (stickers[stickerIndex] == 'B') {
                        *location = ST7735_BLUE;
                    }
                    else {
                        *location = COLOR_UNSET_RGB565;   // not entered yet
                    }
                    stickerIndex++;
                }
            }
        }
    }
}

/* Draws the unfolded cube. */
static void draw_cube(const uint8_t stickers[NUM_STICKERS])
{
    char letters[NUM_STICKERS + 1];
    uint16_t map[MAP_HEIGHT][MAP_WIDTH];
    colors_to_letters(stickers, letters);
    display_stickers_to_map(letters, map);

    for (int x = 0; x < MAP_WIDTH; x++) {
        for (int y = 0; y < MAP_HEIGHT; y++) {
            if (map[y][x] != 0) {
                fillRect(cell_x(x), cell_y(y), STICKER_SIZE, STICKER_SIZE, map[y][x]);
            }
        }
    }
}

/* Draws (or erases, with black) the outline around sticker `index`. */
static void draw_outline(uint8_t index, uint16_t color)
{
    uint8_t row, col;
    app_sticker_cell(index, &row, &col);
    drawRectWH(cell_x(col) - 1, cell_y(row) - 1, STICKER_SIZE + 2, STICKER_SIZE + 2, color);
}

static void erase_outline(void)
{
    if (last_cursor < NUM_STICKERS) {
        draw_outline(last_cursor, ST7735_BLACK);
        last_cursor = NUM_STICKERS;
    }
}

/* Screen colour of each StickerColor. */
static const uint16_t COLOR_RGB565[NUM_COLORS] = {
    ST7735_WHITE, ST7735_YELLOW, ST7735_RED, ST7735_ORANGE, ST7735_GREEN, ST7735_BLUE
};

/* Remote key that paints each colour, in key order, for the legend.
 * Must match IR_MAP in input.c (Reese's picks for the 17-key remote). */
static const uint8_t KEY_COLORS[NUM_COLORS] = {
    COLOR_RED, COLOR_WHITE, COLOR_GREEN, COLOR_ORANGE, COLOR_BLUE, COLOR_YELLOW
};

/* One row of "1[] 2[] ... 6[]": which number key paints which colour. */
static void draw_color_legend(uint8_t y)
{
    char digit[2] = {0, 0};
    for (uint8_t k = 0; k < NUM_COLORS; k++) {
        uint8_t x = (uint8_t)(4 + k * 20);
        digit[0] = (char)('1' + k);
        drawText(x, y, digit, ST7735_WHITE, ST7735_BLACK, 1);
        fillRect(x + 7, y, 8, 8, COLOR_RGB565[KEY_COLORS[k]]);
    }
}

/* Blanks the text area under the cube. */
static void clear_text(void)
{
    fillRect(0, TEXT_TOP, tft_width, tft_height - TEXT_TOP, ST7735_BLACK);
}

void display_init(void)
{
    spi_init(SPI_PORT, 1000000);
    gpio_set_function(SPI_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SPI_TX, GPIO_FUNC_SPI);
    tft_spi_init();
    TFT_BlackTab_Initialize();
    setTextWrap(true);
    fillScreen(ST7735_BLACK);
}

void display_show_entry(const uint8_t stickers[NUM_STICKERS], uint8_t cursor)
{
    char line[24];
    bool is_center = cursor % STICKERS_PER_FACE == CENTER_STICKER_OFFSET;

    erase_outline();
    draw_cube(stickers);
    draw_outline(cursor, is_center ? ST7735_CYAN : ST7735_MAGENTA);
    last_cursor = cursor;

    clear_text();
    if (is_center) {
        snprintf(line, sizeof line, "Center %c fixed", FACE_LETTERS[cursor / STICKERS_PER_FACE]);
    } else {
        snprintf(line, sizeof line, "Sticker %c%u",
                 FACE_LETTERS[cursor / STICKERS_PER_FACE],
                 (unsigned)(cursor % STICKERS_PER_FACE) + 1);
    }
    drawText(4, TEXT_TOP + 4, line, ST7735_WHITE, ST7735_BLACK, 1);
    drawText(4, TEXT_TOP + 18, "Arrows move OK solve", ST7735_CYAN, ST7735_BLACK, 1);
    drawText(4, TEXT_TOP + 30, "0 erase     * clear", ST7735_CYAN, ST7735_BLACK, 1);
    draw_color_legend(TEXT_TOP + 44);
}

void display_show_message(const char *message)
{
    /* The entered cube stays on screen so the bad sticker can be found. */
    erase_outline();
    clear_text();
    drawText(4, TEXT_TOP + 4, "Can't solve:", ST7735_RED, ST7735_BLACK, 1);
    drawText(4, TEXT_TOP + 18, message, ST7735_WHITE, ST7735_BLACK, 1);
}

void display_show_solution(const uint8_t stickers[NUM_STICKERS],
                           const Solution *solution, uint8_t step)
{
    char line[24];

    erase_outline();
    draw_cube(stickers);
    clear_text();

    if (step < solution->length) {
        snprintf(line, sizeof line, "Move %u of %u", (unsigned)step + 1, (unsigned)solution->length);
        drawText(4, TEXT_TOP + 4, line, ST7735_WHITE, ST7735_BLACK, 1);
        drawText(4, TEXT_TOP + 18, move_name(solution->moves[step]), ST7735_YELLOW, ST7735_BLACK, 2);
    } else {
        snprintf(line, sizeof line, "Solved in %u moves", (unsigned)solution->length);
        drawText(4, TEXT_TOP + 4, line, ST7735_GREEN, ST7735_BLACK, 1);
    }
    drawText(4, TEXT_TOP + 40, "< > step    OK edit", ST7735_CYAN, ST7735_BLACK, 1);
}
