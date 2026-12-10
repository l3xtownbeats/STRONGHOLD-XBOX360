#include "guest_frame.h"

#include <limits.h>

StrongholdGuestFrameResult stronghold_guest_frame_rgb565_to_be16(
    const StrongholdGuestMemory *memory,
    uint32_t guest_pixels_va,
    uint32_t width,
    uint32_t height,
    uint32_t pitch_bytes,
    uint8_t *destination,
    size_t destination_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (memory == NULL || memory->bytes == NULL || guest_pixels_va == 0u ||
        width == 0u || height == 0u || destination == NULL ||
        (uint64_t)pitch_bytes < (uint64_t)width * 2u || (pitch_bytes & 1u) != 0u)
        return STRONGHOLD_GUEST_FRAME_INVALID;

    const size_t row_bytes = (size_t)width * 2u;
    if (row_bytes / (size_t)width != 2u ||
        (size_t)height > SIZE_MAX / row_bytes)
        return STRONGHOLD_GUEST_FRAME_SIZE_OVERFLOW;
    const size_t output_bytes = row_bytes * (size_t)height;
    if (output_bytes > destination_capacity)
        return STRONGHOLD_GUEST_FRAME_DESTINATION_TOO_SMALL;

    const size_t preceding_rows = (size_t)(height - 1u);
    if (preceding_rows != 0u &&
        (size_t)pitch_bytes > (SIZE_MAX - row_bytes) / preceding_rows)
        return STRONGHOLD_GUEST_FRAME_SIZE_OVERFLOW;
    const size_t source_bytes = preceding_rows * (size_t)pitch_bytes + row_bytes;
    if (!stronghold_guest_memory_contains(memory, guest_pixels_va, source_bytes))
        return STRONGHOLD_GUEST_FRAME_SOURCE_OUT_OF_BOUNDS;

    const size_t source_offset = (size_t)(guest_pixels_va - memory->guest_base);
    const uint8_t *const source = memory->bytes + source_offset;
    for (uint32_t y = 0u; y < height; ++y) {
        const uint8_t *const src_row = source + (size_t)y * pitch_bytes;
        uint8_t *const dst_row = destination + (size_t)y * row_bytes;
        for (uint32_t x = 0u; x < width; ++x) {
            const size_t offset = (size_t)x * 2u;
            /* Texture uploads take 16-bit words in the big-endian Xenon CPU byte order. */
            dst_row[offset] = src_row[offset + 1u];
            dst_row[offset + 1u] = src_row[offset];
        }
    }

    if (written_bytes != NULL)
        *written_bytes = output_bytes;
    return STRONGHOLD_GUEST_FRAME_OK;
}

static uint8_t expand5(uint32_t value)
{
    return (uint8_t)((value << 3) | (value >> 2));
}

static uint8_t expand6(uint32_t value)
{
    return (uint8_t)((value << 2) | (value >> 4));
}

StrongholdGuestFrameResult stronghold_guest_frame_rgb565_to_rgba8(
    const StrongholdGuestMemory *memory,
    uint32_t guest_pixels_va,
    uint32_t width,
    uint32_t height,
    uint32_t pitch_bytes,
    uint8_t *destination,
    size_t destination_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;

    if (memory == NULL || memory->bytes == NULL ||
        guest_pixels_va == 0u || width == 0u || height == 0u ||
        destination == NULL ||
        (uint64_t)pitch_bytes < (uint64_t)width * 2u ||
        (pitch_bytes & 1u) != 0u)
        return STRONGHOLD_GUEST_FRAME_INVALID;

    const size_t row_bytes = (size_t)width * 4u;
    if (row_bytes / (size_t)width != 4u)
        return STRONGHOLD_GUEST_FRAME_SIZE_OVERFLOW;
    const size_t output_bytes = row_bytes * (size_t)height;
    if (output_bytes / (size_t)height != row_bytes)
        return STRONGHOLD_GUEST_FRAME_SIZE_OVERFLOW;
    if (output_bytes > destination_capacity)
        return STRONGHOLD_GUEST_FRAME_DESTINATION_TOO_SMALL;

    const size_t source_row_bytes = (size_t)width * 2u;
    const size_t preceding_rows = (size_t)(height - 1u);
    if (preceding_rows != 0u &&
        (size_t)pitch_bytes > (SIZE_MAX - source_row_bytes) / preceding_rows)
        return STRONGHOLD_GUEST_FRAME_SIZE_OVERFLOW;
    const size_t source_bytes =
        preceding_rows * (size_t)pitch_bytes + source_row_bytes;
    if (!stronghold_guest_memory_contains(
            memory, guest_pixels_va, source_bytes))
        return STRONGHOLD_GUEST_FRAME_SOURCE_OUT_OF_BOUNDS;

    const size_t source_offset = (size_t)(guest_pixels_va - memory->guest_base);
    const uint8_t *const source = memory->bytes + source_offset;
    for (uint32_t y = 0u; y < height; ++y) {
        const uint8_t *const src_row = source + (size_t)y * pitch_bytes;
        uint8_t *const dst_row = destination + (size_t)y * row_bytes;
        for (uint32_t x = 0u; x < width; ++x) {
            const size_t source_index = (size_t)x * 2u;
            const uint32_t pixel =
                (uint32_t)src_row[source_index] |
                ((uint32_t)src_row[source_index + 1u] << 8);
            const uint32_t red = (pixel >> 11) & 0x1Fu;
            const uint32_t green = (pixel >> 5) & 0x3Fu;
            const uint32_t blue = pixel & 0x1Fu;
            const size_t destination_index = (size_t)x * 4u;
            dst_row[destination_index + 0u] = expand5(red);
            dst_row[destination_index + 1u] = expand6(green);
            dst_row[destination_index + 2u] = expand5(blue);
            dst_row[destination_index + 3u] = 0xFFu;
        }
    }

    if (written_bytes != NULL)
        *written_bytes = output_bytes;
    return STRONGHOLD_GUEST_FRAME_OK;
}
