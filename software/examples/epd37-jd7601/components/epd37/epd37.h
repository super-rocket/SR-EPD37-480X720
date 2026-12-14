#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#define EPD37_WIDTH 480
#define EPD37_HEIGHT 720
#define EPD37_FRAME_BYTES ((size_t)EPD37_WIDTH * EPD37_HEIGHT / 2)

typedef enum {
    EPD37_BLACK = 0, EPD37_WHITE = 1, EPD37_YELLOW = 2,
    EPD37_RED = 3, EPD37_BLUE = 5, EPD37_GREEN = 6,
} epd37_color_t;

/* Call from one task. init prepares panel power and DMA. No refresh. */
esp_err_t epd37_init(void);
bool epd37_is_initialized(void);
/* Raw column-major 4bpp wire data: X=0..479, then Y=719..0 within each
 * column, high nibble first. Each call wakes, refreshes, powers off and sleeps.
 * Use epd_display for application row-major frames. */
esp_err_t epd37_show(const uint8_t *frame, size_t length);
