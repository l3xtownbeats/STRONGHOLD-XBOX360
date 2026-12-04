#include "gm1_decode.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    GM1_HEADER_BYTES = 88,
    GM1_PALETTE_BYTES = 5120,
    GM1_IMAGE_COUNT = 1,
    GM1_OFFSETS = GM1_HEADER_BYTES + GM1_PALETTE_BYTES,
    GM1_SIZES = GM1_OFFSETS + 4,
    GM1_IMAGE_HEADERS = GM1_SIZES + 4,
    GM1_DATA = GM1_IMAGE_HEADERS + 16,
    WIDTH = 2,
    HEADER_HEIGHT = 10,
    TYPE5_STORED_HEIGHT = HEADER_HEIGHT - 7,
    TYPE5_DATA_BYTES = WIDTH * TYPE5_STORED_HEIGHT * 2,
    TYPE7_DATA_BYTES = WIDTH * HEADER_HEIGHT * 2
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

static uint8_t *make_fixture(uint32_t type, uint16_t height,
                             uint32_t payload_bytes, size_t *file_size)
{
    *file_size = GM1_DATA + payload_bytes;
    uint8_t *data = (uint8_t *)calloc(*file_size, 1u);
    if (data == NULL)
        return NULL;

    put32(data + 12, GM1_IMAGE_COUNT);
    put32(data + 20, type);
    put32(data + GM1_OFFSETS, 0u);
    put32(data + GM1_SIZES, payload_bytes);
    put16(data + GM1_IMAGE_HEADERS, WIDTH);
    put16(data + GM1_IMAGE_HEADERS + 2u, height);

    for (uint32_t i = 0u; i < payload_bytes / 2u; ++i)
        put16(data + GM1_DATA + (size_t)i * 2u, (uint16_t)(0x7C00u + i));

    return data;
}

static int test_type5_uses_height_minus_seven(void)
{
    size_t file_size = 0u;
    uint8_t *fixture = make_fixture(
        5u, HEADER_HEIGHT, TYPE5_DATA_BYTES, &file_size);
    if (fixture == NULL)
        return 0;

    StrongholdGm1EntryInfo info;
    StrongholdGm1Image image;
    const int info_ok = stronghold_gm1_get_entry_info(
        fixture, file_size, 0u, &info);
    const int decode_ok = stronghold_gm1_decode_image(
        fixture, file_size, 0u, &image);

    int ok = info_ok && decode_ok;
    if (decode_ok) {
        ok = ok &&
             info.height == HEADER_HEIGHT &&
             image.width == WIDTH &&
             image.height == TYPE5_STORED_HEIGHT &&
             image.rgba_bytes == (size_t)WIDTH * TYPE5_STORED_HEIGHT * 4u &&
             image.rgba[0] == 248u &&
             image.rgba[1] == 0u &&
             image.rgba[2] == 0u &&
             image.rgba[3] == 255u;
        stronghold_gm1_image_free(&image);
    }
    free(fixture);
    return ok;
}

static int test_type7_does_not_apply_padding(void)
{
    size_t file_size = 0u;
    uint8_t *fixture = make_fixture(
        7u, HEADER_HEIGHT, TYPE7_DATA_BYTES, &file_size);
    if (fixture == NULL)
        return 0;

    StrongholdGm1Image image;
    const int decoded = stronghold_gm1_decode_image(
        fixture, file_size, 0u, &image);
    int ok = decoded && image.width == WIDTH &&
             image.height == HEADER_HEIGHT &&
             image.rgba_bytes == (size_t)WIDTH * HEADER_HEIGHT * 4u;
    if (decoded)
        stronghold_gm1_image_free(&image);
    free(fixture);
    return ok;
}

static int test_type5_rejects_header_without_seven_rows(void)
{
    size_t file_size = 0u;
    uint8_t *fixture = make_fixture(5u, 7u, 0u, &file_size);
    if (fixture == NULL)
        return 0;

    StrongholdGm1Image image;
    const int decoded = stronghold_gm1_decode_image(
        fixture, file_size, 0u, &image);
    if (decoded)
        stronghold_gm1_image_free(&image);
    free(fixture);
    return !decoded;
}

int main(void)
{
    if (!test_type5_uses_height_minus_seven()) {
        fputs("FAIL: GM1 type-5 seven-row height padding\n", stderr);
        return 1;
    }
    if (!test_type7_does_not_apply_padding()) {
        fputs("FAIL: GM1 type-7 height was incorrectly adjusted\n", stderr);
        return 1;
    }
    if (!test_type5_rejects_header_without_seven_rows()) {
        fputs("FAIL: invalid GM1 type-5 height accepted\n", stderr);
        return 1;
    }
    puts("PASS: GM1 type-5 seven-row padding; type-7 unchanged");
    return 0;
}
