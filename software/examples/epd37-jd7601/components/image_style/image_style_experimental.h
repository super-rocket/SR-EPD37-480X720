#pragma once
#include "image_style.h"
// Called after public argument validation; three padded error rows are required.
bool image_style_render_experimental(const image_style_source_t *source, unsigned width, unsigned height,
    image_style_t style, uint8_t *frame, void *workspace,
    image_style_yield_t yield, void *context);
