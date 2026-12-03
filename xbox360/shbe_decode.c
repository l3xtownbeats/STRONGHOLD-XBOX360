#include "shbe_decode.h"

#include <string.h>

static uint16_t read_u16_be(const uint8_t *bytes)
{
    return (uint16_t)(((uint16_t)bytes[0] << 8) | (uint16_t)bytes[1]);
}

static uint32_t read_u32_be(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 24) |
           ((uint32_t)bytes[1] << 16) |
           ((uint32_t)bytes[2] << 8) |
           (uint32_t)bytes[3];
}

static uint32_t shbe_crc32(const uint8_t *bytes, size_t length)
{
    uint32_t crc = 0xFFFFFFFFu;

    for (size_t i = 0u; i < length; ++i) {
        crc ^= bytes[i];
        for (uint32_t bit = 0u; bit < 8u; ++bit) {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }

    return crc ^ 0xFFFFFFFFu;
}

bool stronghold_shbe_decode_rgba8(
    uint8_t *file_data,
    size_t file_size,
    StrongholdShbeImage *image)
{
    if (image == NULL)
        return false;

    *image = (StrongholdShbeImage){ 0 };
    if (file_data == NULL ||
        file_size < STRONGHOLD_SHBE_HEADER_BYTES +
                    STRONGHOLD_SHBE_IMAGE_PREFIX_BYTES)
        return false;

    if (memcmp(file_data, "SHBE", 4u) != 0 ||
        read_u16_be(file_data + 4u) != STRONGHOLD_SHBE_VERSION ||
        read_u16_be(file_data + 6u) != STRONGHOLD_SHBE_KIND_RGBA8)
        return false;

    const uint32_t expected_pixels = read_u32_be(file_data + 8u);
    const uint32_t expected_crc = read_u32_be(file_data + 12u);
    const uint8_t *const payload = file_data + STRONGHOLD_SHBE_HEADER_BYTES;
    const size_t payload_bytes = file_size - STRONGHOLD_SHBE_HEADER_BYTES;

    const uint32_t width = read_u32_be(payload);
    const uint32_t height = read_u32_be(payload + 4u);
    if (width == 0u || height == 0u ||
        width > STRONGHOLD_SHBE_MAX_DIMENSION ||
        height > STRONGHOLD_SHBE_MAX_DIMENSION ||
        (size_t)width > SIZE_MAX / (size_t)height)
        return false;

    const size_t pixel_count = (size_t)width * (size_t)height;
    if (pixel_count > UINT32_MAX || pixel_count > SIZE_MAX / 4u ||
        expected_pixels != (uint32_t)pixel_count)
        return false;

    const size_t rgba_bytes = pixel_count * 4u;
    if (rgba_bytes > SIZE_MAX - STRONGHOLD_SHBE_IMAGE_PREFIX_BYTES ||
        payload_bytes != STRONGHOLD_SHBE_IMAGE_PREFIX_BYTES + rgba_bytes)
        return false;

    if (shbe_crc32(payload, payload_bytes) != expected_crc)
        return false;

    image->width = width;
    image->height = height;
    image->pixel_count = (uint32_t)pixel_count;
    image->rgba_bytes = rgba_bytes;
    image->rgba = file_data + STRONGHOLD_SHBE_HEADER_BYTES +
                  STRONGHOLD_SHBE_IMAGE_PREFIX_BYTES;
    return true;
}
