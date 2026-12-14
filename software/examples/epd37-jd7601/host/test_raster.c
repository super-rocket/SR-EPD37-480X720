/* Verify actual production conversion using native display coordinates. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "epd37_raster.h"
#include "epd37.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)
enum { WIDTH = 480, HEIGHT = 720, BYTES = 172800 };

static void source_pixel(uint8_t *source, unsigned x, unsigned y, uint8_t color)
{
    size_t byte = (size_t)y * 240 + x / 2;
    if (x & 1) source[byte] = (source[byte] & 0xf0) | color;
    else source[byte] = (source[byte] & 0x0f) | (color << 4);
}

static uint8_t wire_pixel(const uint8_t *wire, unsigned x, unsigned y)
{
    /* Independent expected address equation: column x, bottom-first. */
    unsigned wire_y = 719 - y;
    size_t offset = (size_t)x * 360 + wire_y / 2;
    return (wire_y & 1) ? wire[offset] & 15 : wire[offset] >> 4;
}

static void corners(void)
{
    uint8_t *source = malloc(BYTES), *allocation = malloc(BYTES + 2);
    CHECK(source && allocation);
    memset(source, 0, BYTES); memset(allocation, 0xa7, BYTES + 2);
    source_pixel(source, 0, 719, 3); source_pixel(source, 0, 718, 5);
    source_pixel(source, 0, 0, 1); source_pixel(source, 0, 1, 6);
    source_pixel(source, 479, 719, 2); source_pixel(source, 479, 718, 0);
    source_pixel(source, 479, 0, 6); source_pixel(source, 479, 1, 5);
    /* An off-axis marker distinguishes transpose from rotation. */
    source_pixel(source, 12, 37, 3); source_pixel(source, 37, 12, 5);
    uint8_t *wire = allocation + 1;
    CHECK(epd37_raster_to_wire(source, BYTES, wire, BYTES) == ESP_OK);
    CHECK(wire[0] == 0x35 && wire[359] == 0x61);
    CHECK(wire[172440] == 0x20 && wire[172799] == 0x56);
    CHECK(wire_pixel(wire, 12, 37) == 3 && wire_pixel(wire, 37, 12) == 5);
    CHECK(allocation[0] == 0xa7 && allocation[BYTES + 1] == 0xa7);
    free(allocation); free(source);
}

static uint8_t expected_color(unsigned x, unsigned y)
{
    static const uint8_t palette[] = {0, 1, 2, 3, 5, 6};
    return palette[(x * 17 + y * 23 + (x >> 3) + 2 * (y >> 3)) % 6];
}

static void all_coordinates(void)
{
    uint8_t *source = malloc(BYTES + 2), *copy = malloc(BYTES + 2), *output = malloc(BYTES + 2);
    CHECK(source && copy && output);
    memset(source, 0xa7, BYTES + 2); memset(output, 0xa7, BYTES + 2);
    for (unsigned y = 0; y < HEIGHT; y++)
        for (unsigned x = 0; x < WIDTH; x++) source_pixel(source + 1, x, y, expected_color(x, y));
    memcpy(copy, source, BYTES + 2);
    CHECK(epd37_raster_to_wire(source + 1, BYTES, output + 1, BYTES) == ESP_OK);
    unsigned checked = 0;
    for (unsigned y = 0; y < HEIGHT; y++)
        for (unsigned x = 0; x < WIDTH; x++) {
            CHECK(wire_pixel(output + 1, x, y) == expected_color(x, y));
            checked++;
        }
    CHECK(checked == 345600);
    CHECK(!memcmp(source, copy, BYTES + 2));
    CHECK(output[0] == 0xa7 && output[BYTES + 1] == 0xa7);
    free(output); free(copy); free(source);
}

static void invalid(void)
{
    uint8_t *source = malloc(BYTES), *wire = malloc(BYTES), *before = malloc(BYTES);
    CHECK(source && wire && before);
    memset(source, 0x11, BYTES); memset(wire, 0xa7, BYTES); memcpy(before, wire, BYTES);
    CHECK(epd37_raster_to_wire(NULL, BYTES, wire, BYTES) != ESP_OK);
    CHECK(epd37_raster_to_wire(source, BYTES, NULL, BYTES) != ESP_OK);
    CHECK(epd37_raster_to_wire(source, BYTES - 1, wire, BYTES) != ESP_OK);
    CHECK(epd37_raster_to_wire(source, BYTES + 1, wire, BYTES) != ESP_OK);
    CHECK(epd37_raster_to_wire(source, BYTES, wire, BYTES - 1) != ESP_OK);
    CHECK(epd37_raster_to_wire(source, BYTES, wire, BYTES + 1) != ESP_OK);
    CHECK(epd37_raster_to_wire(source, BYTES, source, BYTES) == ESP_ERR_INVALID_ARG);
    CHECK(!memcmp(wire, before, BYTES));
    free(before); free(wire); free(source);
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (!strcmp(argv[1], "raster-corners-and-nibble-order")) corners();
    else if (!strcmp(argv[1], "raster-all-345600-coordinates")) all_coordinates();
    else if (!strcmp(argv[1], "raster-invalid-lengths-and-pointers")) invalid();
    else { fprintf(stderr, "Unknown case: %s\n", argv[1]); return 2; }
    printf("PASS %s\n", argv[1]);
    return 0;
}
