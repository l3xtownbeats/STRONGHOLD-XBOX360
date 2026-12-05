#include "gm1_decode.h"

/* Mirrors the exact seven-row-short profile found in the HD TYPE_MISC1 corpus. */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    HEADER = 88,
    PALETTE = 5120,
    COUNT = 1,
    OFFSETS = HEADER + PALETTE,
    SIZES = OFFSETS + 4,
    IMAGE_HEADERS = SIZES + 4,
    DATA = IMAGE_HEADERS + 16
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

static uint8_t *make_fixture(uint32_t stored_bytes, size_t *size_out)
{
    const size_t size = DATA + stored_bytes;
    uint8_t *bytes = (uint8_t *)calloc(1u, size);
    if (bytes == NULL)
        return NULL;
    put32(bytes + 12, COUNT);
    put32(bytes + 20, 5); /* TYPE_MISC1 */
    put32(bytes + OFFSETS, 0);
    put32(bytes + SIZES, stored_bytes);
    put16(bytes + IMAGE_HEADERS, 2);     /* width */
    put16(bytes + IMAGE_HEADERS + 2, 9); /* declared height */
    if (stored_bytes >= 4u) {
        /* RGB555 red and green, little-endian. */
        put16(bytes + DATA, 0x7C00u);
        put16(bytes + DATA + 2, 0x03E0u);
    }
    *size_out = size;
    return bytes;
}

static int test_exact_seven_row_payload(void)
{
    size_t size = 0;
    uint8_t *bytes = make_fixture(2u * (9u - 7u) * 2u, &size);
    if (bytes == NULL)
        return 0;
    StrongholdGm1Image image = { 0 };
    const int decoded = stronghold_gm1_decode_image(
        bytes, size, 0, &image);
    const int ok = decoded &&
        image.width == 2u &&
        image.height == 2u &&
        image.declared_height == 9u &&
        image.rgba_bytes == 16u &&
        image.rgba[0] == 248u && image.rgba[1] == 0u &&
        image.rgba[2] == 0u && image.rgba[3] == 255u &&
        image.rgba[4] == 0u && image.rgba[5] == 248u &&
        image.rgba[6] == 0u && image.rgba[7] == 255u;
    stronghold_gm1_image_free(&image);
    free(bytes);
    return ok;
}

static int test_full_height_payload(void)
{
    size_t size = 0;
    uint8_t *bytes = make_fixture(2u * 9u * 2u, &size);
    if (bytes == NULL)
        return 0;
    StrongholdGm1Image image = { 0 };
    const int decoded = stronghold_gm1_decode_image(
        bytes, size, 0, &image);
    const int ok = decoded &&
        image.height == 9u &&
        image.declared_height == 9u &&
        image.rgba_bytes == 2u * 9u * 4u;
    stronghold_gm1_image_free(&image);
    free(bytes);
    return ok;
}

static int test_rejects_other_short_payload(void)
{
    size_t size = 0;
    uint8_t *bytes = make_fixture(2u * (9u - 6u) * 2u, &size);
    if (bytes == NULL)
        return 0;
    StrongholdGm1Image image = { 0 };
    const int decoded = stronghold_gm1_decode_image(
        bytes, size, 0, &image);
    stronghold_gm1_image_free(&image);
    free(bytes);
    return !decoded;
}

int main(void)
{
    if (!test_exact_seven_row_payload()) {
        fputs("FAIL: exact seven-row-short TYPE_MISC1 payload\n", stderr);
        return 1;
    }
    if (!test_full_height_payload()) {
        fputs("FAIL: full-height TYPE_MISC1 payload\n", stderr);
        return 1;
    }
    if (!test_rejects_other_short_payload()) {
        fputs("FAIL: accepted unrecognised short TYPE_MISC1 payload\n", stderr);
        return 1;
    }
    puts("PASS: GM1 TYPE_MISC1 exact stored-height decoding and strict bounds");
    return 0;
}
