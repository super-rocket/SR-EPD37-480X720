/* Single-task adapter for EPD037A02 / JD7601. */
#include "epd.h"
#include "epd37_raster.h"
#include "esp_heap_caps.h"
#include <string.h>

esp_err_t epd_bus_init(void) { return epd37_init(); }
esp_err_t epd_display(const uint8_t *frame)
{
    if (!frame) return ESP_ERR_INVALID_ARG;
    uint8_t *wire = heap_caps_malloc(EPD_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!wire) return ESP_ERR_NO_MEM;
    esp_err_t err = epd37_raster_to_wire(frame, EPD_BYTES, wire, EPD_BYTES);
    if (err == ESP_OK) err = epd37_show(wire, EPD_BYTES);
    heap_caps_free(wire);
    return err;
}

void epd_set_pixel(uint8_t *frame, int x, int y, uint8_t color)
{
    if (!frame || x < 0 || x >= EPD_WIDTH || y < 0 || y >= EPD_HEIGHT) return;
    if (!(color <= 3 || color == 5 || color == 6)) return;
    size_t offset = ((size_t)y * EPD_WIDTH + x) / 2;
    frame[offset] = (x & 1) ? ((frame[offset] & 0xf0) | color)
                          : ((frame[offset] & 0x0f) | (color << 4));
}

void epd_color_bars(uint8_t *frame)
{
    if (!frame) return;
    static const uint8_t colors[] = {EPD_BLACK, EPD_WHITE, EPD_YELLOW,
                                     EPD_RED, EPD_BLUE, EPD_GREEN};
    for (int y = 0; y < EPD_HEIGHT; ++y) {
        unsigned bar = (unsigned)y * 6 / EPD_HEIGHT;
        memset(frame + (size_t)y * EPD_WIDTH / 2, colors[bar] * 0x11, EPD_WIDTH / 2);
    }
}
