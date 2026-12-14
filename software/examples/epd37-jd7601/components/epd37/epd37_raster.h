#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

/* Convert a 480x720 row-major 4bpp frame (high nibble = even X) into
 * JD7601 wire order: columns X=0..479, high nibble Y=719, low nibble Y=718,
 * then Y=717/716 through Y=1/0. Buffers must be distinct and non-overlapping.
 */
esp_err_t epd37_raster_to_wire(const uint8_t *source, size_t source_len,
                             uint8_t *wire, size_t wire_len);
