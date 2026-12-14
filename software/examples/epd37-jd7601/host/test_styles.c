/* Check both ways to supply RGB data. No hardware or external input. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "image_style.h"
#include "epd37.h"
#include "pattern.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); return 1; \
} } while (0)

static const uint8_t *read_line(void *source, unsigned y)
{
    if (y >= EPD37_HEIGHT) return NULL;
    return (const uint8_t *)source + (size_t)y * EPD37_WIDTH * 3;
}

static const uint8_t *missing_line(void *source, unsigned y)
{
    return y == 15 ? NULL : read_line(source, y);
}

int main(void)
{
    const unsigned w = EPD37_WIDTH, h = EPD37_HEIGHT;
    const size_t n = (size_t)w * h * 3, m = EPD37_FRAME_BYTES;
    const size_t k = image_style_workspace_bytes(w);
    uint8_t *rgb = malloc(n), *copy = malloc(n), *a = malloc(m), *b = malloc(m);
    void *scratch = malloc(k);
    CHECK(rgb && copy && a && b && scratch);
    pattern_fill(rgb);
    memcpy(copy, rgb, n);
    image_style_source_t source = {.row = read_line, .context = rgb};
    for (unsigned i = 0; i < IMAGE_STYLE_COUNT; ++i) {
        image_style_t style = (image_style_t)i;
        CHECK(image_style_render(rgb,n,w,h,style,a,m,scratch,k,NULL,NULL));
        memset(scratch, 0x55, k);
        memset(b, 0xcc, m);
        CHECK(image_style_render_rows(&source,w,h,style,b,m,scratch,k,NULL,NULL));
        CHECK(memcmp(a,b,m) == 0 && memcmp(rgb,copy,n) == 0);
        CHECK(!image_style_render(rgb,n-1,w,h,style,a,m,scratch,k,NULL,NULL));
        CHECK(!image_style_render(rgb,n,w,h,style,a,m-1,scratch,k,NULL,NULL));
        CHECK(!image_style_render(rgb,n,w,h,style,a,m,scratch,k-1,NULL,NULL));
        source.row = missing_line;
        CHECK(!image_style_render_rows(&source,w,h,style,b,m,scratch,k,NULL,NULL));
        source.row = read_line;
    }
    free(scratch);
    free(b);
    free(a);
    free(copy);
    free(rgb);
    printf("OK: %u styles, full and streamed RGB inputs\n", (unsigned)IMAGE_STYLE_COUNT);
    return 0;
}
