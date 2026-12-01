/*
 * display.c
 *
 * PLACEHOLDER for the TFT display layer. Intentionally empty.
 */
#include "display.h"

#ifdef PICO_BUILD
#include "ST7735_TFT.h"
#include "hw.h"
#include "hardware/spi.h"
#include "hardware/timer.h"
#include <stdbool.h>
#include "pico/stdlib.h"
#include <stdio.h>
#else
#include <time.h>
#endif

#define IR_GPIO 15

void display_init(void)
{
    stdio_init_all();
    spi_init(SPI_PORT, 1000000);
    gpio_set_function(SPI_SCK, GPIO_FUNC_SPI);
    gpio_set_function(SPI_TX, GPIO_FUNC_SPI);
    tft_spi_init();
    TFT_BlackTab_Initialize();
    setTextWrap(true);
    fillScreen(ST7735_BLACK);
    drawText(10, 20, "Hello World", ST7735_WHITE, ST7735_BLACK, 1);
    drawText(10, 40, "RG GB", ST7735_WHITE, ST7735_BLACK, 1);

    Cube initCube;
    cube_reset(&initCube);
    display_show_cube(&initCube);
}

void display_show_cube(const Cube *cube)
{
    char stickers[NUM_STICKERS + 1];
    uint16_t map[MAP_HEIGHT][MAP_WIDTH];
    cube_to_stickers(cube, stickers);
    display_stickers_to_map(stickers, map);

    // Draw each sticker on the map
    for (int x = 0; x < MAP_WIDTH; x++) {
        for (int y = 0; y < MAP_HEIGHT; y++) {
            if (map[y][x] != 0) {
                // 128 x 160 display
                fillRect(x * (STICKER_SIZE + STICKER_GAP) + MAP_OFFSET_X,
                         y * (STICKER_SIZE + STICKER_GAP) + MAP_OFFSET_Y,
                         STICKER_SIZE, STICKER_SIZE, map[y][x]);
            }
        }
    }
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

    uint8_t stickerIndex = 0;
    // Outer two loops go through blocks of nine (or 1 face at a time) on the map
    for (int8_t facex = 0; facex < MAP_WIDTH / 3; facex++) {
        for (int8_t facey = 0; facey < MAP_HEIGHT / 3; facey++) {

            // Inner two loops go through all 9 squares of each face
            for (int8_t x = 0; x < FACE_LENGTH; x++) {
                for (int8_t y = 0; y < FACE_LENGTH; y++) {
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
                        stickerIndex++;
                    }
                }
            }

        }
    }
}

void display_input_cube() {

    // Initial setup of the map
    Cube initCube;
    cube_reset(&initCube);
    char stickers[NUM_STICKERS + 1];
    uint16_t map[MAP_HEIGHT][MAP_WIDTH];
    cube_to_stickers(&initCube, stickers);
    display_stickers_to_map(stickers, map);
    int8_t x = 4;
    int8_t y = 4;
    display_cursor(y, x, -1, -1);

    int count = 0;
    char msg[16];

    gpio_init(IR_GPIO);
    gpio_set_dir(IR_GPIO, GPIO_IN);
    gpio_pull_up(IR_GPIO);

    uint32_t code = 0;
    uint64_t value = 0;
    uint64_t start = 0;
    uint64_t end = 0;
    uint32_t i = 0;
    uint8_t command = 0;

    char buf[32];
    char key[32];

    while (true) {
        bool start_found = false;
        while (!start_found) {
            while (gpio_get(IR_GPIO));
            start = time_us_64();
            while (!gpio_get(IR_GPIO));   // wait for rising edge
            end = time_us_64();           // record time
            uint64_t low_time = end - start;
            if (low_time > 8000 && low_time < 10000) {  // =9ms
                start = time_us_64();
                while (gpio_get(IR_GPIO));
                end = time_us_64();
                uint64_t high_time = end - start;
                if (high_time > 4000 && high_time < 5000) {
                    start_found = true;
                    code = 0;
                }
            }
        }

        // Now we got start bit, move on to recording high / low input
        for (i = 0; i < 32; i++) {
            code = code >> 1;
            while (!gpio_get(IR_GPIO)); // wait for a clean rising edge
            start = time_us_64();
            while (gpio_get(IR_GPIO));
            end = time_us_64();
            value = end - start;
            if (value > 1000) {
                code = code | 0X80000000;
            }
        }

        // Display Results
        uint8_t addr = code & 0XFF;
        uint8_t addr_inv = (code >> 8) & 0XFF;
        uint8_t cmd = (code >> 16) & 0XFF;
        uint8_t cmd_inv = (code >> 24) & 0XFF;

        // Validating command and address
        if (addr_inv == (uint8_t)(~addr) && cmd_inv == (uint8_t)(~cmd)) {
            command = cmd;
        }

        // Process the command 
        switch (cmd) {
            // Up
            case 0x18:
                if (y > 0 && map[y - 1][x] != 0) {
                    y--;
                    display_cursor(y,x,y+1,x);
                }
                break;
            // Right
            case 0x5A:
                if (x < 11 && map[y][x + 1] != 0) {
                    x++;
                    display_cursor(y,x,y,x-1);
                }
                break;
            // Left
            case 0x08:
                if (x > 0 && map[y][x - 1] != 0) {
                    x--;
                    display_cursor(y,x,y,x+1);
                }
                break;
            // Down
            case 0x52:
                if (y < 8 && map[y + 1][x] != 0) {
                    y++;
                    display_cursor(y,x,y-1,x);
                }
                break;
            // 1, red
            case 0x45:
                display_change_color(y,x,ST7735_RED,map);
                break;
            // 2, white
            case 0x46:
                display_change_color(y,x,ST7735_WHITE,map);
                break;
            // 3, green
            case 0x47:
                display_change_color(y,x,ST7735_GREEN,map);
                break;
            // 4, orange
            case 0x44:
                display_change_color(y,x,ST7735_ORANGE,map);
                break;
            // 5, blue
            case 0x40:
                display_change_color(y,x,ST7735_BLUE,map);
                break;
            // 6, yellow
            case 0x43:
                display_change_color(y,x,ST7735_YELLOW,map);
                break;   
            default:
                break;             
        }

        sleep_ms(500);
    }
}

void display_cursor(const int8_t y, const int8_t x, const int8_t lasty, const int8_t lastx) {
    drawRectWH(x * (STICKER_SIZE + STICKER_GAP) - 1 + MAP_OFFSET_X,
                y * (STICKER_SIZE + STICKER_GAP) - 1 + MAP_OFFSET_Y,
                STICKER_SIZE + 2, STICKER_SIZE + 2, ST7735_WHITE);
    
    if (lasty != -1 && lastx != -1) {
        drawRectWH(lastx * (STICKER_SIZE + STICKER_GAP) - 1 + MAP_OFFSET_X,
                lasty * (STICKER_SIZE + STICKER_GAP) - 1 + MAP_OFFSET_Y,
                STICKER_SIZE + 2, STICKER_SIZE + 2, ST7735_BLACK);
    }
}

void display_change_color(const int8_t y, const int8_t x, const uint16_t color, uint16_t map[MAP_HEIGHT][MAP_WIDTH]) {
    map[y][x] = color;
    fillRect(x * (STICKER_SIZE + STICKER_GAP) + MAP_OFFSET_X,
                y * (STICKER_SIZE + STICKER_GAP)  + MAP_OFFSET_Y,
                STICKER_SIZE, STICKER_SIZE, color);
}

void display_map_to_stickers(const uint16_t map[MAP_HEIGHT][MAP_WIDTH], char stickers[NUM_STICKERS + 1])
{
    uint8_t stickerIndex = 0;
    // Outer two loops go through blocks of nine (or 1 face at a time) on the map
    for (int8_t facex = 0; facex < MAP_WIDTH / 3; facex++) {
        for (int8_t facey = 0; facey < MAP_HEIGHT / 3; facey++) {

            // Inner two loops go through all 9 squares of each face
            for (int8_t x = 0; x < FACE_LENGTH; x++) {
                for (int8_t y = 0; y < FACE_LENGTH; y++) {
                    const uint16_t *location = &map[(facey * 3) + y][(facex * 3) + x];
                    if (*location != 0) {
                        if (*location == ST7735_WHITE) {
                            stickers[stickerIndex] = 'U';
                        }
                        else if (*location == ST7735_RED) {
                            stickers[stickerIndex] = 'R';
                        }
                        else if (*location == ST7735_GREEN) {
                            stickers[stickerIndex] = 'F';
                        }
                        else if (*location == ST7735_YELLOW) {
                            stickers[stickerIndex] = 'D';
                        }
                        else if (*location == ST7735_ORANGE) {
                            stickers[stickerIndex] = 'L';
                        }
                        else if (*location == ST7735_BLUE) {
                            stickers[stickerIndex] = 'B';
                        }
                        stickerIndex++;
                    }
                }
            }

        }
    }
    stickers[NUM_STICKERS] = '\0';
}

void display_show_message(const char *message)
{
    (void)message;
}

void display_show_progress(uint8_t move_number, uint8_t move_count)
{
    (void)move_number;
    (void)move_count;
}
