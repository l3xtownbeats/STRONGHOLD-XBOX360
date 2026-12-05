#include "gm1_decode.h"
#include "tgx_decode.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    GM1_HEADER_BYTES = 88,
    GM1_PALETTE_BYTES = 5120,
    GM1_OFFSETS = GM1_HEADER_BYTES + GM1_PALETTE_BYTES,
    GM1_SIZES = GM1_OFFSETS + 4,
    GM1_IMAGE_HEADERS = GM1_SIZES + 4,
    GM1_DATA = GM1_IMAGE_HEADERS + 16,
    TYPE5_WIDTH = 30,
    TYPE5_HEIGHT = 23,
    TYPE5_STORED_HEIGHT = 16,
    TYPE5_ENTRY_BYTES = TYPE5_WIDTH * TYPE5_STORED_HEIGHT * 2,
    TYPE5_FILE_BYTES = GM1_DATA + TYPE5_ENTRY_BYTES,
    TYPE7_WIDTH = 2,
    TYPE7_HEIGHT = 1,
    TYPE7_ENTRY_BYTES = TYPE7_WIDTH * TYPE7_HEIGHT * 2,
    TYPE7_FILE_BYTES = GM1_DATA + TYPE7_ENTRY_BYTES
};

static void put16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void put32(uint8_t *p, uint32_t value)
{
    put16(p, (uint16_t)value);
    put16(p + 2, (uint16_t)(value >> 16));
}

/* The GM1 image decoder only reaches this function for TGX-backed types. */
bool stronghold_tgx_decode_rle(
    const uint8_t *input, size_t input_size,
    uint32_t width, uint32_t height,
    const uint16_t *palette, uint8_t color,
    uint8_t *rgba, size_t rgba_capacity)
{
    (void)input;
    (void)input_size;
    (void)width;
    (void)height;
    (void)palette;
    (void)color;
    (void)rgba;
    (void)rgba_capacity;
    return false;
}

static void make_type5_fixture(uint8_t fixture[TYPE5_FILE_BYTES])
{
    memset(fixture, 0, TYPE5_FILE_BYTES);
    put32(fixture + 12, 1u);
    put32(fixture + 20, 5u);
    put32(fixture + GM1_OFFSETS, 0u);
    put32(fixture + GM1_SIZES, TYPE5_ENTRY_BYTES);
    put16(fixture + GM1_IMAGE_HEADERS, TYPE5_WIDTH);
    put16(fixture + GM1_IMAGE_HEADERS + 2, TYPE5_HEIGHT);

    /* Opaque ARGB1555 pixels; type 5 stores only the first 16 of 23 rows. */
    for (size_t i = 0; i < TYPE5_WIDTH * TYPE5_STORED_HEIGHT; ++i)
        put16(fixture + GM1_DATA + i * 2u, 0x8000u);
    put16(fixture + GM1_DATA, 0xFC00u); /* opaque red */
    put16(fixture + GM1_DATA + 2u, 0x83E0u); /* opaque green */
    put16(fixture + GM1_DATA +
          (TYPE5_WIDTH * TYPE5_STORED_HEIGHT - 1u) * 2u, 0x801Fu);
}

static int test_type5_height_padding(void)
{
    uint8_t fixture[TYPE5_FILE_BYTES];
    make_type5_fixture(fixture);
    StrongholdGm1Image image = { 0 };
    if (!stronghold_gm1_decode_image(
            fixture, sizeof(fixture), 0u, &image))
        return 0;

    const size_t first = 0u;
    const size_t second = 4u;
    const size_t last_stored =
        (TYPE5_WIDTH * TYPE5_STORED_HEIGHT - 1u) * 4u;
    const size_t first_padding =
        (TYPE5_WIDTH * TYPE5_STORED_HEIGHT) * 4u;
    const size_t last_padding =
        (TYPE5_WIDTH * TYPE5_HEIGHT - 1u) * 4u;
    const int ok =
        image.width == TYPE5_WIDTH &&
        image.height == TYPE5_HEIGHT &&
        image.rgba_bytes == (size_t)TYPE5_WIDTH * TYPE5_HEIGHT * 4u &&
        image.rgba[first + 0u] == 248u &&
        image.rgba[first + 1u] == 0u &&
        image.rgba[first + 2u] == 0u &&
        image.rgba[first + 3u] == 255u &&
        image.rgba[second + 0u] == 0u &&
        image.rgba[second + 1u] == 248u &&
        image.rgba[second + 2u] == 0u &&
        image.rgba[second + 3u] == 255u &&
        image.rgba[last_stored + 2u] == 248u &&
        image.rgba[last_stored + 3u] == 255u &&
        image.rgba[first_padding + 0u] == 0u &&
        image.rgba[first_padding + 1u] == 0u &&
        image.rgba[first_padding + 2u] == 0u &&
        image.rgba[first_padding + 3u] == 0u &&
        image.rgba[last_padding + 3u] == 0u;
    stronghold_gm1_image_free(&image);
    return ok;
}

static int test_type5_rejects_wrong_payload_height(void)
{
    uint8_t fixture[TYPE5_FILE_BYTES];
    make_type5_fixture(fixture);
    put16(fixture + GM1_IMAGE_HEADERS + 2, TYPE5_HEIGHT - 1u);
    StrongholdGm1Image image = { 0 };
    const int accepted = stronghold_gm1_decode_image(
        fixture, sizeof(fixture), 0u, &image);
    stronghold_gm1_image_free(&image);
    return !accepted;
}

static int test_type7_full_height_and_argb1555_alpha(void)
{
    uint8_t fixture[TYPE7_FILE_BYTES];
    memset(fixture, 0, sizeof(fixture));
    put32(fixture + 12, 1u);
    put32(fixture + 20, 7u);
    put32(fixture + GM1_OFFSETS, 0u);
    put32(fixture + GM1_SIZES, TYPE7_ENTRY_BYTES);
    put16(fixture + GM1_IMAGE_HEADERS, TYPE7_WIDTH);
    put16(fixture + GM1_IMAGE_HEADERS + 2, TYPE7_HEIGHT);
    put16(fixture + GM1_DATA, 0x7C00u); /* transparent red */
    put16(fixture + GM1_DATA + 2u, 0xFC00u); /* opaque red */

    StrongholdGm1Image image = { 0 };
    if (!stronghold_gm1_decode_image(
            fixture, sizeof(fixture), 0u, &image))
        return 0;
    const int ok =
        image.width == TYPE7_WIDTH &&
        image.height == TYPE7_HEIGHT &&
        image.rgba_bytes == TYPE7_WIDTH * TYPE7_HEIGHT * 4u &&
        image.rgba[0] == 248u && image.rgba[3] == 0u &&
        image.rgba[4] == 248u && image.rgba[7] == 255u;
    stronghold_gm1_image_free(&image);
    return ok;
}

int main(void)
{
    if (!test_type5_height_padding()) {
        fputs("FAIL: type-5 omitted rows must remain transparent\n", stderr);
        return 1;
    }
    if (!test_type5_rejects_wrong_payload_height()) {
        fputs("FAIL: type-5 accepted an invalid stored-height payload\n", stderr);
        return 2;
    }
    if (!test_type7_full_height_and_argb1555_alpha()) {
        fputs("FAIL: type-7 ARGB1555 full-height/alpha decode\n", stderr);
        return 3;
    }
    puts("PASS: GM1 type-5 height padding and ARGB1555 alpha semantics");
    return 0;
}
