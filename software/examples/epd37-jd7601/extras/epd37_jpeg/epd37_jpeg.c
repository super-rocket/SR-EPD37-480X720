/* Extracted from the frame's photo_styles_prepare_jpeg(). */
#include "epd37_jpeg.h"
#include "epd37.h"
#include "esp_heap_caps.h"
#include "jpeg_decoder.h"

#define RGB_BYTES ((size_t)EPD37_WIDTH * EPD37_HEIGHT * 3u)

esp_err_t epd37_decode_jpeg(const uint8_t *jpeg, size_t length, uint8_t **rgb)
{
    if (!rgb) return ESP_ERR_INVALID_ARG;
    *rgb = NULL;
    if (!jpeg || length < 4 || length > 512u * 1024u) return ESP_ERR_INVALID_ARG;
    esp_jpeg_image_cfg_t cfg = {
        .indata = (uint8_t *)jpeg, .indata_size = (uint32_t)length,
        .out_format = JPEG_IMAGE_FORMAT_RGB888, .out_scale = JPEG_IMAGE_SCALE_0
    };
    esp_jpeg_image_output_t info = {0};
    esp_err_t err = esp_jpeg_get_image_info(&cfg, &info);
    if (err != ESP_OK) return err;
    if (info.width != EPD37_WIDTH || info.height != EPD37_HEIGHT ||
        info.output_len != RGB_BYTES) return ESP_ERR_INVALID_SIZE;
    uint8_t *decoded = heap_caps_malloc(RGB_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!decoded) return ESP_ERR_NO_MEM;
    cfg.outbuf = decoded;
    cfg.outbuf_size = RGB_BYTES;
    err = esp_jpeg_decode(&cfg, &info);
    if (err != ESP_OK || info.width != EPD37_WIDTH || info.height != EPD37_HEIGHT ||
        info.output_len != RGB_BYTES) {
        heap_caps_free(decoded);
        return err != ESP_OK ? err : ESP_ERR_INVALID_SIZE;
    }
    *rgb = decoded;
    return ESP_OK;
}
