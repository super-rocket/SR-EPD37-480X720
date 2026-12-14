#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    IMAGE_STYLE_NATURAL,
    IMAGE_STYLE_VIVID,
    IMAGE_STYLE_SOFT,
    IMAGE_STYLE_POSTER,
    IMAGE_STYLE_MONO,
    IMAGE_STYLE_RETRO,
    // Append only: existing values are persisted and used by BLE clients.
    IMAGE_STYLE_RICH,
    IMAGE_STYLE_PERCEPTUAL,
    IMAGE_STYLE_STUCKI,
    IMAGE_STYLE_ATKINSON,
    IMAGE_STYLE_CLEAN,
    IMAGE_STYLE_SMOOTH,
    IMAGE_STYLE_EDGECLEAN,
    IMAGE_STYLE_ORDERED,
    IMAGE_STYLE_SOLID,
    IMAGE_STYLE_COUNT
} image_style_t;

/* The renderer requests y-1, y and y+1 in order. Returned rows remain valid
 * throughout that output row. A JPEG decoder can retain just two MCU blocks. */
typedef const uint8_t *(*image_style_row_t)(void *context, unsigned y);
typedef struct {
    const uint8_t *pixels;
    image_style_row_t row;
    void *context;
} image_style_source_t;
typedef void (*image_style_yield_t)(void *context);
const char *image_style_name(image_style_t style);
size_t image_style_workspace_bytes(unsigned width);
// The input remains untouched. Output is packed K/W/Y/R/B/G, high nibble first.
bool image_style_render(const uint8_t *rgb, size_t rgb_len, unsigned width,
                        unsigned height, image_style_t style,
                        uint8_t *frame, size_t frame_len,
                        void *workspace, size_t workspace_len,
                        image_style_yield_t yield, void *context);
bool image_style_render_rows(const image_style_source_t *source, unsigned width, unsigned height,
                             image_style_t style, uint8_t *frame, size_t frame_len,
                             void *workspace, size_t workspace_len, image_style_yield_t yield, void *context);
static inline bool image_style_neighbors(const image_style_source_t *source, unsigned w, unsigned h,
                                         unsigned y, const uint8_t *rows[3]) {
    for (unsigned i = 0; i < 3; ++i) {
        unsigned row = i == 0 ? (y ? y - 1 : 0) : (i == 2 && y+1 < h ? y+1 : y);
        rows[i] = source->row ? source->row(source->context, row) : source->pixels + (size_t)row*w*3;
        if (!rows[i]) return false;
    }
    return true;
}
