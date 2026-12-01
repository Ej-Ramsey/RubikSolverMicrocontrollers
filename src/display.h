/*
 * display.h
 *
 * TFT display layer for 128 x 160 st7735 screen using the ST7735 library
 * 
 * Top of screen has the unfolded cube, 12 x 9 stickers of 10 pixels.
 * Bottom of screen has 6 lines of text, 21 characters each.
 *
 * Program is set up so the PC console and tests still build.
 */
#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>

#include "cube.h"

void display_init(void);                                    // Set up SPI and the TFT
void display_show_cube(const Cube *cube);                   // Draw the unfolded cube
void display_show_message(const char *message);             // Show status / error text
void display_show_progress(uint8_t move_number, uint8_t move_count);   // Solve progress

#endif /* DISPLAY_H */
