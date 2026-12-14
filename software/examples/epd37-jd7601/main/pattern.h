#pragma once
#include <stdint.h>

/* RGB888, 480x720. The black L at top left marks native orientation.
 * Pure inks, grayscale, mixed color gradients and fine detail. */
static inline void pattern_fill(uint8_t *rgb)
{
    static const uint8_t ink[6][3] = {
        {0,0,0}, {255,255,255}, {255,255,0}, {255,0,0}, {0,0,255}, {0,255,0}
    };
    for (unsigned y = 0; y < 720; ++y) {
        for (unsigned x = 0; x < 480; ++x) {
            const unsigned u = x * 255 / 479;
            for (unsigned c = 0; c < 3; ++c) {
                unsigned value;
                if (y < 64) {
                    value = ((x >= 12 && x < 23 && y >= 8 && y < 56) ||
                             (y >= 45 && y < 56 && x >= 12 && x < 54)) ? 0 : 255;
                } else if (y < 184) {
                    value = ink[x / 80][c];
                } else if (y < 264) {
                    value = u;
                } else if (y < 584) {
                    unsigned v = (y - 264) * 255 / 319;
                    value = c == 0 ? u : c == 1 ? v : (510 - u - v) / 2;
                } else if (y < 680) {
                    unsigned k = 2 + (y - 584) / 24;
                    value = (ink[k][c] * (255 - u) + ink[k == 5 ? 2 : k + 1][c] * u) / 255;
                } else {
                    unsigned s = 1u << (x / 96);
                    value = ((x / s + (y - 680) / s) & 1u) ? 255 : 0;
                }
                *rgb++ = (uint8_t)value;
            }
        }
    }
}
