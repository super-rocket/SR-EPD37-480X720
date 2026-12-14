#pragma once
#include "image_style.h"

/* Called after public argument validation; uses two padded error rows from
 * the existing workspace and never changes the input RGB image. */
bool image_style_render_low_noise(const image_style_source_t *source, unsigned width, unsigned height,
    image_style_t style, uint8_t *frame, void *workspace,
    image_style_yield_t yield, void *context);
