#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

/* Optional input adapter. On success the caller owns *rgb and must
 * release it with heap_caps_free(). This function never refreshes the panel. */
esp_err_t epd37_decode_jpeg(const uint8_t *jpeg, size_t length, uint8_t **rgb);
