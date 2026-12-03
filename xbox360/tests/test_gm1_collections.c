#include "gm1_decode.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    HEADER = 88,
    PALETTE = 5120,
    COUNT = 2,
    OFFSETS = HEADER + PALETTE,
    SIZES = OFFSETS + COUNT * 4,
    IMAGE_HEADERS = SIZES + COUNT * 4,
    DATA = IMAGE_HEADERS + COUNT * 16,
    ENTRY_BYTES = 515,
    FILE_BYTES = DATA + COUNT * ENTRY_BYTES
};

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, (uint16_t)v);
    put16(p + 2, (uint16_t)(v >> 16));
}

static void put_header(uint8_t *p, uint16_t x, uint8_t part)
{
    put16(p, 1);
    put16(p + 2, 1);
    put16(p + 4, x);
    put16(p + 6, 0);
    p[8] = part;
    p[9] = 2;
}

static void make_fixture(uint8_t *p)
{
    memset(p, 0, FILE_BYTES);
    put32(p + 12, COUNT);
    put32(p + 20, 3);
    put32(p + OFFSETS, 0);
    put32(p + OFFSETS + 4, ENTRY_BYTES);
    put32(p + SIZES, ENTRY_BYTES);
    put32(p + SIZES + 4, ENTRY_BYTES);
    put_header(p + IMAGE_HEADERS, 0, 0);
    put_header(p + IMAGE_HEADERS + 16, 1, 1);
    // Each entry: 512-byte diamond prefix, then a 1x1 TGX literal pixel.
    p[DATA + 512] = 0;
    p[DATA + 513] = 0x00;
    p[DATA + 514] = 0x7C;
    p[DATA + ENTRY_BYTES + 512] = 0;
    p[DATA + ENTRY_BYTES + 513] = 0xE0;
    p[DATA + ENTRY_BYTES + 514] = 0x03;
}

static int test_two_part_collection(void)
{
    uint8_t fixture[FILE_BYTES];
    make_fixture(fixture);
    StrongholdGm1TileCollections result = { 0 };
    if (!stronghold_gm1_decode_tile_collections(
            fixture, sizeof(fixture), &result))
        return 0;
    const int ok =
        result.collection_count == 1 &&
        result.items[0].first_entry == 0 &&
        result.items[0].part_count == 2 &&
        result.items[0].width == 2 &&
        result.items[0].height == 1 &&
        result.items[0].rgba_bytes == 8 &&
        result.items[0].rgba[0] == 248 &&
        result.items[0].rgba[1] == 0 &&
        result.items[0].rgba[2] == 0 &&
        result.items[0].rgba[3] == 255 &&
        result.items[0].rgba[4] == 0 &&
        result.items[0].rgba[5] == 248 &&
        result.items[0].rgba[6] == 0 &&
        result.items[0].rgba[7] == 255;
    stronghold_gm1_tile_collections_free(&result);
    return ok;
}

static int test_horizontal_offset_is_included_in_bounds(void)
{
    uint8_t fixture[FILE_BYTES];
    make_fixture(fixture);
    fixture[IMAGE_HEADERS + 13] = 3;
    StrongholdGm1TileCollections result = { 0 };
    if (!stronghold_gm1_decode_tile_collections(
            fixture, sizeof(fixture), &result))
        return 0;
    const int ok =
        result.collection_count == 1 &&
        result.items[0].width == 3 &&
        result.items[0].height == 1 &&
        result.items[0].rgba_bytes == 12 &&
        result.items[0].rgba[0] == 0 &&
        result.items[0].rgba[1] == 248 &&
        result.items[0].rgba[2] == 0 &&
        result.items[0].rgba[3] == 255 &&
        result.items[0].rgba[4] == 0 &&
        result.items[0].rgba[5] == 0 &&
        result.items[0].rgba[6] == 0 &&
        result.items[0].rgba[7] == 0 &&
        result.items[0].rgba[8] == 248 &&
        result.items[0].rgba[9] == 0 &&
        result.items[0].rgba[10] == 0 &&
        result.items[0].rgba[11] == 255;
    stronghold_gm1_tile_collections_free(&result);
    return ok;
}

static int test_rejects_broken_partition(void)
{
    uint8_t fixture[FILE_BYTES];
    make_fixture(fixture);
    fixture[IMAGE_HEADERS + 16 + 8] = 0; // second entry must be part 1
    StrongholdGm1TileCollections result = { 0 };
    const int accepted = stronghold_gm1_decode_tile_collections(
        fixture, sizeof(fixture), &result);
    stronghold_gm1_tile_collections_free(&result);
    return !accepted;
}

int main(void)
{
    if (!test_two_part_collection()) {
        fputs("FAIL: two-part collection reconstruction\n", stderr);
        return 1;
    }
    if (!test_rejects_broken_partition()) {
        fputs("FAIL: malformed part partition accepted\n", stderr);
        return 1;
    }
    if (!test_horizontal_offset_is_included_in_bounds()) {
        fputs("FAIL: horizontal offset omitted from collection bounds\\n", stderr);
        return 1;
    }
    puts("PASS: GM1 multi-part collection reconstruction, offsets and bounds checks");
    return 0;
}
