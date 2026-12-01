/*
 * display.c
 *
 * TFT display layer.
 * 
 * Draws through four small primitives (clear_screen, clear_band, draw_text_at,
 * draw_sticker_at) that use the ST7735 library on the Pico.
 */
#include "display.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "rubiks_constants.h"

/* ------------------------------------------------------------ */
/* Layout                                                       */
/* ------------------------------------------------------------ */
#define SCREEN_WIDTH 128                                // Pixels across (portrait)
#define NET_COLS 12                                     // Net width in stickers (L F R B side by side)
#define NET_ROWS 9                                      // Net height in stickers (U, middle row, D)
#define FACE_SIZE 3                                     // Stickers along one edge of a face
#define CELL 10                                         // Pixels per sticker with 1 pixel gap
#define STICKER_SIZE (CELL - 1)                         // Colored square of one sticker
#define NET_X ((SCREEN_WIDTH - NET_COLS * CELL) / 2)    // Left edge of net
#define NET_Y 2                                         // Top edge of the net
#define TEXT_Y (NET_Y + NET_ROWS * CELL + 3)            // First text line
#define TEXT_X 1                                        // Left margin of text
#define LINE_HEIGHT 10                                  // Pixels per text line (7-pixel font + spacing)
#define TEXT_LINES 6                                    // Lines of text below the net
#define LINE_CHARS 21                                   // Characters per line (6 pixels each)
#define MESSAGE_LINE 0                                  // First line used by display_show_message()
#define MESSAGE_LINES 4                                 // Lines the message may use
#define PROGRESS_LINE 5                                 // Line used by display_show_progress()

// Letters cube_to_stickers() uses for the six faces, in face order
static const char FACE_LETTERS[NUM_FACES + 1] = "URFDLB";

// Grid position (in stickers) of each face's top-left sticker, U R F D L B.
static const uint8_t FACE_COL[NUM_FACES] = { 3, 6, 3, 3, 0, 9 };
static const uint8_t FACE_ROW[NUM_FACES] = { 0, 3, 3, 6, 3, 3 };

// Text colors
typedef enum { TEXT_NORMAL, TEXT_GOOD } TextStyle;

// Drawing
static void clear_screen(void);
static void clear_band(int y, int height);
static void draw_text_at(int x, int y, const char *text, TextStyle style);
static void draw_sticker_at(int x, int y, uint8_t face);

/* ------------------------------------------------------------ */
/* Text helpers                                                 */
/* ------------------------------------------------------------ */

// Pixel row of text line 'line'.
static int line_y(uint8_t line) {
    return TEXT_Y + line * LINE_HEIGHT;
}

// Clears one text line, then writes 'text' on it (cut off at the width).
static void draw_line(uint8_t line, const char *text, TextStyle style) {
    char clipped[LINE_CHARS + 1];
    snprintf(clipped, sizeof clipped, "%s", text);
    clear_band(line_y(line), LINE_HEIGHT);
    draw_text_at(TEXT_X, line_y(line), clipped, style);
}

// Copies the next line's worth of '*text' into line, breaking at the last space that fits, and moves '*text' past it.
static void next_wrapped_line(const char **text, char line[LINE_CHARS + 1]) {
    const char *start = *text;
    size_t length = strlen(start);

    if (length > LINE_CHARS) {
        length = LINE_CHARS;
        for (size_t i = LINE_CHARS; i > 0; i--) {
            if (start[i] == ' ') {
                length = i;
                break;
            }
        }
    }
    memcpy(line, start, length);
    line[length] = '\0';

    start += length;
    while (*start == ' ') {
        start++;
    }
    *text = start;
}

/* ------------------------------------------------------------ */
/* Public functions                                             */
/* ------------------------------------------------------------ */

void display_show_cube(const Cube *cube)
{
    char stickers[NUM_STICKERS + 1];
    cube_to_stickers(cube, stickers);

    for (uint8_t i = 0; i < NUM_STICKERS; i++) {
        // Sticker i is on face i / 9, read left to right, top to bottom, exactly as the faces are laid out in the net.
        uint8_t face = i / STICKERS_PER_FACE;
        uint8_t k = i % STICKERS_PER_FACE;
        int col = FACE_COL[face] + k % FACE_SIZE;
        int row = FACE_ROW[face] + k / FACE_SIZE;

        uint8_t color = (uint8_t)(strchr(FACE_LETTERS, stickers[i]) - FACE_LETTERS);
        draw_sticker_at(NET_X + col * CELL, NET_Y + row * CELL, color);
    }

    // New cube: clear text
    clear_band(TEXT_Y, TEXT_LINES * LINE_HEIGHT);
}

void display_show_message(const char *message)
{
    char line[LINE_CHARS + 1];
    for (uint8_t i = 0; i < MESSAGE_LINES; i++) {
        next_wrapped_line(&message, line);
        draw_line(MESSAGE_LINE + i, line, TEXT_NORMAL);
    }
}

void display_show_progress(uint8_t move_number, uint8_t move_count)
{
    char text[LINE_CHARS + 1];
    if (move_count == 0) {
        draw_line(PROGRESS_LINE, "Already solved", TEXT_GOOD);
    } else if (move_number >= move_count) {
        snprintf(text, sizeof text, "Solved: %u moves", (unsigned)move_count);
        draw_line(PROGRESS_LINE, text, TEXT_GOOD);
    } else {
        snprintf(text, sizeof text, "Move %u of %u", (unsigned)move_number, (unsigned)move_count);
        draw_line(PROGRESS_LINE, text, TEXT_NORMAL);
    }
}

#ifdef PICO_BUILD
/* ------------------------------------------------------------ */
/* Pico: ST7735 screen over SPI                                 */
/* ------------------------------------------------------------ */
#include "hardware/spi.h"
#include "hw.h" // SPI port and CS / DC / RST pins (set in CMakeLists.txt)
#include "ST7735_TFT.h"

// SPI clock and data pins
#ifndef SPI_TFT_SCK
#define SPI_TFT_SCK 10
#endif
#ifndef SPI_TFT_TX
#define SPI_TFT_TX 11
#endif

#define TFT_SPI_HZ 1000000
#define ST7735_ORANGE 0xFD20

// Screen color of each face, U R F D L B: white up, green front.
static const uint16_t FACE_RGB565[NUM_FACES] = {
    ST7735_WHITE, ST7735_RED, ST7735_GREEN, ST7735_YELLOW, ST7735_ORANGE, ST7735_BLUE
};

static const uint16_t TEXT_RGB565[] = {
    [TEXT_NORMAL] = ST7735_WHITE,
    [TEXT_GOOD]   = ST7735_GREEN
};

void display_init(void)
{
    spi_init(SPI_TFT_PORT, TFT_SPI_HZ);
    gpio_set_function(SPI_TFT_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SPI_TFT_TX, GPIO_FUNC_SPI);
    tft_spi_init();
    TFT_BlackTab_Initialize();
    setTextWrap(false);
    clear_screen();
}

static void clear_screen(void) {
    fillScreen(ST7735_BLACK);
}

static void clear_band(int y, int height) {
    fillRect(0, (uint8_t)y, SCREEN_WIDTH, (uint8_t)height, ST7735_BLACK);
}

static void draw_text_at(int x, int y, const char *text, TextStyle style) {
    drawText((uint8_t)x, (uint8_t)y, text, TEXT_RGB565[style], ST7735_BLACK, 1);
}

static void draw_sticker_at(int x, int y, uint8_t face) {
    fillRect((uint8_t)x, (uint8_t)y, STICKER_SIZE, STICKER_SIZE, FACE_RGB565[face]);
}

#else
/* ------------------------------------------------------------ */
/* PC: drawing does nothing                                     */
/* ------------------------------------------------------------ */
void display_init(void) {}
static void clear_screen(void) {}
static void clear_band(int y, int height) { (void)y; (void)height; }
static void draw_text_at(int x, int y, const char *text, TextStyle style) {
    (void)x; (void)y; (void)text; (void)style;
}
static void draw_sticker_at(int x, int y, uint8_t face) {
    (void)x; (void)y; (void)face;
}
#endif
