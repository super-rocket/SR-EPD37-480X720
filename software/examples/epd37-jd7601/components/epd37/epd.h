#pragma once
#include "epd37.h"
#include "board_pins.h"

#define EPD_WIDTH EPD37_WIDTH
#define EPD_HEIGHT EPD37_HEIGHT
#define EPD_BYTES EPD37_FRAME_BYTES
#define EPD_MOSI EPD37_PIN_MOSI
#define EPD_SCLK EPD37_PIN_SCLK
#define EPD_CS EPD37_PIN_CS
#define EPD_DC EPD37_PIN_DC
#define EPD_RST EPD37_PIN_RST
#define EPD_BUSY EPD37_PIN_BUSY

enum { EPD_BLACK=0, EPD_WHITE=1, EPD_YELLOW=2, EPD_RED=3, EPD_BLUE=5, EPD_GREEN=6 };
/* Frames use row-major 4bpp, high nibble = even X. The display adapter converts
 * to panel wire order; the caller must serialize display operations. */
esp_err_t epd_bus_init(void);
esp_err_t epd_display(const uint8_t *frame);
void epd_color_bars(uint8_t *frame);
void epd_set_pixel(uint8_t *frame, int x, int y, uint8_t color);
