/* Single refresh per boot. No networking or storage required. */
#include "epd.h"
#include "image_style.h"
#include "pattern.h"
#include "esp_heap_caps.h"
#include "esp_psram.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DEMO_STYLE IMAGE_STYLE_NATURAL

#ifdef USE_PANEL_BIN
extern const uint8_t panel_start[] asm("_binary_panel_bin_start");
extern const uint8_t panel_end[] asm("_binary_panel_bin_end");
static esp_err_t show_once(void)
{
    return epd37_show(panel_start, (size_t)(panel_end - panel_start));
}
#else
static void yield_rows(void *unused)
{
    (void)unused;
    vTaskDelay(1);
}

static esp_err_t show_once(void)
{
    if (!esp_psram_is_initialized()) {
        ESP_LOGE("demo", "RGB rendering requires PSRAM. Check sdkconfig and the board.");
        return ESP_ERR_INVALID_STATE;
    }
    const uint32_t caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    const size_t n = (size_t)EPD_WIDTH * EPD_HEIGHT * 3;
    const size_t scratch_size = image_style_workspace_bytes(EPD_WIDTH);
    uint8_t *rgb = heap_caps_malloc(n, caps);
    uint8_t *row = heap_caps_malloc(EPD_BYTES, caps);
    void *scratch = heap_caps_malloc(scratch_size, caps);
    esp_err_t err = ESP_ERR_NO_MEM;
    if (rgb && row && scratch) {
        pattern_fill(rgb);
        ESP_LOGI("demo", "Rendering %s", image_style_name(DEMO_STYLE));
        bool ok = image_style_render(rgb, n, EPD_WIDTH, EPD_HEIGHT, DEMO_STYLE,
                                     row, EPD_BYTES, scratch, scratch_size, yield_rows, NULL);
        err = ok ? ESP_OK : ESP_FAIL;
    }
    heap_caps_free(rgb);
    heap_caps_free(scratch);
    if (err == ESP_OK) err = epd_display(row);
    heap_caps_free(row);
    return err;
}
#endif

void app_main(void)
{
    esp_err_t err = epd_bus_init();
    if (err == ESP_OK) err = show_once();
    if (err == ESP_OK) ESP_LOGI("demo", "Refresh sequence finished");
    else ESP_LOGE("demo", "Stopped: %s", esp_err_to_name(err));
}
