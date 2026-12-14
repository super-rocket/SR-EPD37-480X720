#include "epd37_raster.h"
#include "epd37.h"

esp_err_t epd37_raster_to_wire(const uint8_t *source, size_t source_len,
                             uint8_t *wire, size_t wire_len)
{
    if (!source || !wire || source == wire) return ESP_ERR_INVALID_ARG;
    if (source_len != EPD37_FRAME_BYTES || wire_len != EPD37_FRAME_BYTES) {
        return ESP_ERR_INVALID_SIZE;
    }

    const size_t row_bytes = EPD37_WIDTH / 2;
    const size_t column_bytes = EPD37_HEIGHT / 2;
    for (size_t x = 0; x < EPD37_WIDTH; ++x) {
        const unsigned shift = (x & 1) ? 0 : 4;
        for (size_t pair = 0; pair < column_bytes; ++pair) {
            const size_t y = EPD37_HEIGHT - 1 - pair * 2;
            const uint8_t high = (source[y * row_bytes + x / 2] >> shift) & 0x0f;
            const uint8_t low = (source[(y - 1) * row_bytes + x / 2] >> shift) & 0x0f;
            wire[x * column_bytes + pair] = (uint8_t)((high << 4) | low);
        }
    }
    return ESP_OK;
}
