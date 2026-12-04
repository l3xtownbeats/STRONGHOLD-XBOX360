#include "shbe_decode.h"

#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static uint8_t valid[] = {
    'S', 'H', 'B', 'E', 0, 1, 0, 2, 0, 0, 0, 2, 0xE4, 0x29, 0xF0, 0x57,
    0, 0, 0, 2, 0, 0, 0, 1, 0xFF, 0, 0, 0xFF, 0, 0xFF, 0, 0xFF
};

static void put_u32_be(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

static uint32_t crc32_ieee(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < size; ++i) {
        crc ^= data[i];
        for (uint32_t bit = 0u; bit < 8u; ++bit) {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static void test_1920x1080_shbe(void)
{
    enum {
        WIDTH = 1920,
        HEIGHT = 1080,
        HEADER_BYTES = STRONGHOLD_SHBE_HEADER_BYTES,
        PREFIX_BYTES = STRONGHOLD_SHBE_IMAGE_PREFIX_BYTES
    };
    const size_t pixels = (size_t)WIDTH * HEIGHT;
    const size_t rgba_bytes = pixels * 4u;
    const size_t payload_bytes = PREFIX_BYTES + rgba_bytes;
    const size_t file_bytes = HEADER_BYTES + payload_bytes;
    assert(file_bytes == 8294424u);
    assert(file_bytes < 8u * 1024u * 1024u);

    uint8_t *file = (uint8_t *)calloc(1u, file_bytes);
    assert(file != NULL);
    memcpy(file, "SHBE", 4u);
    file[4] = 0u;
    file[5] = STRONGHOLD_SHBE_VERSION;
    file[6] = 0u;
    file[7] = STRONGHOLD_SHBE_KIND_RGBA8;
    put_u32_be(file + 8u, (uint32_t)pixels);
    put_u32_be(file + 16u, WIDTH);
    put_u32_be(file + 20u, HEIGHT);

    uint8_t *rgba = file + HEADER_BYTES + PREFIX_BYTES;
    memset(rgba, 0x7Fu, rgba_bytes);
    put_u32_be(file + 12u, crc32_ieee(file + HEADER_BYTES, payload_bytes));

    StrongholdShbeImage image = { 0 };
    assert(stronghold_shbe_decode_rgba8(file, file_bytes, &image));
    assert(image.width == WIDTH);
    assert(image.height == HEIGHT);
    assert(image.pixel_count == (uint32_t)pixels);
    assert(image.rgba_bytes == rgba_bytes);
    assert(image.rgba == rgba);
    assert(image.rgba[0] == 0x7Fu);
    assert(image.rgba[rgba_bytes - 1u] == 0x7Fu);
    free(file);
}

int main(void)
{
    StrongholdShbeImage image = { 0 };
    assert(stronghold_shbe_decode_rgba8(valid, sizeof(valid), &image));
    assert(image.width == 2 && image.height == 1 && image.pixel_count == 2 &&
           image.rgba_bytes == 8 && image.rgba == valid + 24);
    assert(image.rgba[0] == 255 && image.rgba[3] == 255 &&
           image.rgba[5] == 255 && image.rgba[7] == 255);

    uint8_t bad[sizeof(valid)];
    memcpy(bad, valid, sizeof(bad));
    bad[31] ^= 1u;
    assert(!stronghold_shbe_decode_rgba8(bad, sizeof(bad), &image) &&
           image.rgba == NULL);
    memcpy(bad, valid, sizeof(bad));
    bad[7] = 3u;
    assert(!stronghold_shbe_decode_rgba8(bad, sizeof(bad), &image));
    memcpy(bad, valid, sizeof(bad));
    bad[11] = 3u;
    assert(!stronghold_shbe_decode_rgba8(bad, sizeof(bad), &image));
    memcpy(bad, valid, sizeof(bad));
    bad[23] = 0u;
    assert(!stronghold_shbe_decode_rgba8(bad, sizeof(bad), &image));
    memcpy(bad, valid, sizeof(bad));
    bad[19] = bad[20] = bad[21] = bad[22] = 0u;
    assert(!stronghold_shbe_decode_rgba8(bad, sizeof(bad), &image));
    assert(!stronghold_shbe_decode_rgba8(valid, sizeof(valid) - 1u, &image));
    assert(!stronghold_shbe_decode_rgba8(NULL, sizeof(valid), &image));
    assert(!stronghold_shbe_decode_rgba8(valid, sizeof(valid), NULL));

    test_1920x1080_shbe();
    return 0;
}
