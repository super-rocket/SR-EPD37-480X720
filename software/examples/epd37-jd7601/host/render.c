/* Offline RGB888 -> logical 4bpp -> JD7601 transfer order. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "epd37.h"
#include "epd37_raster.h"
#include "image_style.h"
#include "pattern.h"

#define RGB_BYTES ((size_t)EPD37_WIDTH * EPD37_HEIGHT * 3)

static bool read_rgb(const char *path, uint8_t *rgb)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        return false;
    }
    bool ok = fread(rgb, 1, RGB_BYTES, f) == RGB_BYTES &&
              fgetc(f) == EOF && !ferror(f);
    if (fclose(f) != 0) ok = false;
    if (!ok) fprintf(stderr, "%s: expected exactly %u bytes of RGB888\n", path, (unsigned)RGB_BYTES);
    return ok;
}

static bool save(const char *path, const uint8_t *data, size_t size)
{
    /* Never truncate an existing RGB source, even through a link or a
     * different spelling of the path. Only replace same-size packed frames. */
    FILE *f = fopen(path, "r+b");
    if (f) {
        if (fseek(f, 0, SEEK_END) != 0 || ftell(f) != (long)size ||
            fseek(f, 0, SEEK_SET) != 0) {
            fprintf(stderr, "%s: refusing to replace a file of another size\n", path);
            fclose(f);
            return false;
        }
        if (size == RGB_BYTES) {
            uint8_t block[4096];
            for (size_t i = 0; i < size; i += sizeof(block)) {
                size_t n = size - i < sizeof(block) ? size - i : sizeof(block);
                if (fread(block, 1, n, f) != n || memcmp(block, data + i, n)) {
                    fprintf(stderr, "%s: existing RGB differs, use an empty directory\n", path);
                    fclose(f);
                    return false;
                }
            }
            return fclose(f) == 0;
        }
    } else if (errno == ENOENT) {
        f = fopen(path, "wb");
    }
    if (!f) {
        perror(path);
        return false;
    }
    bool ok = fwrite(data, 1, size, f) == size;
    if (fclose(f) != 0) ok = false;
    if (!ok) fprintf(stderr, "%s: write failed\n", path);
    return ok;
}

static unsigned pixel(const uint8_t *packed, size_t i)
{
    return (packed[i / 2] >> ((i & 1) ? 0 : 4)) & 15;
}

static bool verify(const uint8_t *row, const uint8_t *wire, image_style_t style)
{
    for (unsigned y = 0; y < EPD37_HEIGHT; ++y) {
        for (unsigned x = 0; x < EPD37_WIDTH; ++x) {
            unsigned code = pixel(row, (size_t)y * EPD37_WIDTH + x);
            unsigned sent = pixel(wire, (size_t)x * EPD37_HEIGHT + EPD37_HEIGHT - 1 - y);
            if ((code > 3 && code != 5 && code != 6) ||
                (style == IMAGE_STYLE_MONO && code > 1) || sent != code) {
                fprintf(stderr, "%s: (%u,%u) row=%u wire=%u\n",
                        image_style_name(style), x, y, code, sent);
                return false;
            }
        }
    }
    return true;
}

static bool render(const uint8_t *rgb, image_style_t style, uint8_t *row, uint8_t *wire,
                   void *work, size_t work_size)
{
    const char *name = image_style_name(style);
    if (!image_style_render(rgb, RGB_BYTES, EPD37_WIDTH, EPD37_HEIGHT, style, row,
                            EPD37_FRAME_BYTES, work, work_size, NULL, NULL) ||
        epd37_raster_to_wire(row, EPD37_FRAME_BYTES, wire, EPD37_FRAME_BYTES) != ESP_OK ||
        !verify(row, wire, style)) {
        fprintf(stderr, "%s: render or conversion failed\n", name);
        return false;
    }
    char a[80], b[80];
    int na = snprintf(a, sizeof(a), "%02u-%s.row.bin", (unsigned)style, name);
    int nb = snprintf(b, sizeof(b), "%02u-%s.wire.bin", (unsigned)style, name);
    if (na < 0 || nb < 0 || (size_t)na >= sizeof(a) || (size_t)nb >= sizeof(b)) return false;
    if (!save(a, row, EPD37_FRAME_BYTES) || !save(b, wire, EPD37_FRAME_BYTES)) return false;
    printf("Verified %s and %s (%u bytes each)\n", a, b, (unsigned)EPD37_FRAME_BYTES);
    return true;
}

int main(int argc, char **argv)
{
    unsigned first = 0, end = IMAGE_STYLE_COUNT;
    if (argc > 3 || (argc == 3 && (!argv[2][0] ||
        strspn(argv[2], "0123456789") != strlen(argv[2]) ||
        strtoul(argv[2], NULL, 10) >= IMAGE_STYLE_COUNT))) {
        fprintf(stderr, "Usage: epd37_render [image.rgb [0..%d]]\n", IMAGE_STYLE_COUNT - 1);
        return EXIT_FAILURE;
    }
    if (argc == 3) {
        first = (unsigned)strtoul(argv[2], NULL, 10);
        end = first + 1;
    }
    int result = EXIT_FAILURE;
    const size_t work_size = image_style_workspace_bytes(EPD37_WIDTH);
    uint8_t *rgb = malloc(RGB_BYTES);
    uint8_t *row = malloc(EPD37_FRAME_BYTES);
    uint8_t *wire = malloc(EPD37_FRAME_BYTES);
    void *work = malloc(work_size);
    if (!rgb || !row || !wire || !work) {
        fprintf(stderr, "Allocation failed\n");
        goto done;
    }
    if (argc == 1) {
        pattern_fill(rgb);
        if (!save("input.rgb", rgb, RGB_BYTES)) goto done;
    } else if (!read_rgb(argv[1], rgb)) {
        goto done;
    }
    for (unsigned i = first; i < end; ++i)
        if (!render(rgb, (image_style_t)i, row, wire, work, work_size)) goto done;
    result = EXIT_SUCCESS;
done:
    free(work);
    free(wire);
    free(row);
    free(rgb);
    return result;
}
