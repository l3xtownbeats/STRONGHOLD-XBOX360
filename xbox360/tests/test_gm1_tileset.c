#include "gm1_decode.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    HEADER_BYTES = 88,
    PALETTE_BYTES = 5120,
    OFFSETS = HEADER_BYTES + PALETTE_BYTES,
    SIZES = OFFSETS + 4,
    IMAGE_HEADERS = SIZES + 4,
    DATA = IMAGE_HEADERS + 16,
    FILE_BYTES = DATA + 512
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

static int test_one_original_diamond_tile(void)
{
    uint8_t fixture[FILE_BYTES];
    memset(fixture, 0, sizeof(fixture));
    put32(fixture + 12, 1u);
    put32(fixture + 20, 3u);
    put32(fixture + OFFSETS, 0u);
    put32(fixture + SIZES, 512u);
    put16(fixture + IMAGE_HEADERS, 30u);
    put16(fixture + IMAGE_HEADERS + 2, 16u);

    /* Each RGB555 pixel is opaque red. */
    for (size_t i = 0u; i < 256u; ++i)
        put16(fixture + DATA + i * 2u, 0x7C00u);

    StrongholdGm1Tileset tileset = { 0 };
    if (!stronghold_gm1_decode_tiles(
            fixture, sizeof(fixture), &tileset))
        return 0;

    const size_t left_edge = ((size_t)0u * 30u + 13u) * 4u;
    const size_t first_pixel = ((size_t)0u * 30u + 14u) * 4u;
    const size_t last_pixel = ((size_t)0u * 30u + 15u) * 4u;
    const int ok =
        tileset.tile_count == 1u &&
        tileset.rgba_bytes == 30u * 16u * 4u &&
        tileset.rgba[first_pixel] == 248u &&
        tileset.rgba[first_pixel + 1u] == 0u &&
        tileset.rgba[first_pixel + 2u] == 0u &&
        tileset.rgba[first_pixel + 3u] == 255u &&
        tileset.rgba[last_pixel + 3u] == 255u &&
        tileset.rgba[left_edge + 3u] == 0u;
    stronghold_gm1_tileset_free(&tileset);
    return ok;
}

int main(void)
{
    if (!test_one_original_diamond_tile()) {
        fputs("FAIL: GM1 type-3 diamond tile decode\n", stderr);
        return 1;
    }
    puts("PASS: GM1 type-3 RGB555 diamond tile decode");
    return 0;
}
