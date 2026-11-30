#ifndef LUMI_ILI9341_H
#define LUMI_ILI9341_H

#include <stdint.h>

#include "board.h"

void ili9341_init(void);
void ili9341_fill(uint16_t color);
void ili9341_fill_rect(uint16_t x, uint16_t y, uint16_t width,
                       uint16_t height, uint16_t color);
void ili9341_write_pixels(uint16_t x, uint16_t y, uint16_t width,
                          uint16_t height, const uint16_t *pixels);

#endif
