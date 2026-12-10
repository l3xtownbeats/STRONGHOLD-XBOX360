#include "guest_frame.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void test_rgb565_primary_colours_and_padded_pitch(void)
{
    enum { ARENA_BYTES = 64, BASE = 0x1000, PIXELS = 0x1010 };
    uint8_t arena[ARENA_BYTES] = {0};
    uint8_t rgba[2u * 2u * 4u] = {0};
    size_t written = 0u;
    StrongholdGuestMemory memory;
    assert(stronghold_guest_memory_init(&memory, arena, BASE, sizeof(arena)));

    /* Two RGB565 pixels per row; the last two bytes are pitch padding. */
    const uint8_t rows[] = {
        0x00, 0xF8, 0xE0, 0x07, 0xAA, 0xBB, 0xCC, 0xDD,
        0x1F, 0x00, 0xFF, 0xFF, 0xEE, 0xEF, 0xA0, 0xA1
    };
    memcpy(arena + (PIXELS - BASE), rows, sizeof(rows));

    assert(stronghold_guest_frame_rgb565_to_rgba8(
        &memory, PIXELS, 2u, 2u, 8u, rgba, sizeof(rgba), &written) ==
        STRONGHOLD_GUEST_FRAME_OK);
    assert(written == sizeof(rgba));

    /* Red, green, blue, white. */
    const uint8_t expected[] = {
        255, 0, 0, 255,
        0, 255, 0, 255,
        0, 0, 255, 255,
        255, 255, 255, 255
    };
    assert(memcmp(rgba, expected, sizeof(expected)) == 0);
}

static void test_rgb565_native_upload_bytes_are_big_endian_and_tightly_packed(void)
{
    enum { ARENA_BYTES = 64, BASE = 0x1000, PIXELS = 0x1010 };
    uint8_t arena[ARENA_BYTES] = {0};
    uint8_t native_pixels[8] = {0};
    size_t written = 0u;
    StrongholdGuestMemory memory;
    assert(stronghold_guest_memory_init(&memory, arena, BASE, sizeof(arena)));
    const uint8_t rows[] = {
        0x00, 0xF8, 0xE0, 0x07, 0xAA, 0xBB,
        0x1F, 0x00, 0xFF, 0xFF, 0xEE, 0xEF
    };
    memcpy(arena + (PIXELS - BASE), rows, sizeof(rows));
    assert(stronghold_guest_frame_rgb565_to_be16(
        &memory, PIXELS, 2u, 2u, 6u,
        native_pixels, sizeof(native_pixels), &written) ==
        STRONGHOLD_GUEST_FRAME_OK);
    assert(written == sizeof(native_pixels));
    const uint8_t expected[] = {
        0xF8, 0x00, 0x07, 0xE0,
        0x00, 0x1F, 0xFF, 0xFF
    };
    assert(memcmp(native_pixels, expected, sizeof(expected)) == 0);
    assert(memcmp(arena + (PIXELS - BASE), rows, sizeof(rows)) == 0);
}

static void test_native_conversion_rejects_small_destination_and_out_of_bounds(void)
{
    uint8_t arena[32] = {0}, out[7] = {0};
    size_t written = 99u;
    StrongholdGuestMemory memory;
    assert(stronghold_guest_memory_init(&memory, arena, 0x6000u, sizeof(arena)));
    assert(stronghold_guest_frame_rgb565_to_be16(
        &memory, 0x6000u, 2u, 2u, 4u, out, sizeof(out), &written) ==
        STRONGHOLD_GUEST_FRAME_DESTINATION_TOO_SMALL);
    assert(written == 0u);
    assert(stronghold_guest_frame_rgb565_to_be16(
        &memory, 0x601Cu, 2u, 2u, 4u, out, sizeof(out), &written) ==
        STRONGHOLD_GUEST_FRAME_SOURCE_OUT_OF_BOUNDS);
}

static void test_rejects_short_pitch(void)
{
    uint8_t arena[64] = {0}, out[16] = {0};
    StrongholdGuestMemory memory;
    assert(stronghold_guest_memory_init(&memory, arena, 0x2000u, sizeof(arena)));
    assert(stronghold_guest_frame_rgb565_to_rgba8(
        &memory, 0x2010u, 2u, 2u, 2u, out, sizeof(out), NULL) ==
        STRONGHOLD_GUEST_FRAME_INVALID);
}

static void test_rejects_out_of_bounds_surface(void)
{
    uint8_t arena[32] = {0}, out[16] = {0};
    StrongholdGuestMemory memory;
    assert(stronghold_guest_memory_init(&memory, arena, 0x3000u, sizeof(arena)));
    assert(stronghold_guest_frame_rgb565_to_rgba8(
        &memory, 0x301Cu, 2u, 2u, 4u, out, sizeof(out), NULL) ==
        STRONGHOLD_GUEST_FRAME_SOURCE_OUT_OF_BOUNDS);
}

static void test_rejects_small_destination_and_resets_size(void)
{
    uint8_t arena[32] = {0}, out[15] = {0};
    size_t written = 99u;
    StrongholdGuestMemory memory;
    assert(stronghold_guest_memory_init(&memory, arena, 0x4000u, sizeof(arena)));
    assert(stronghold_guest_frame_rgb565_to_rgba8(
        &memory, 0x4000u, 2u, 2u, 4u, out, sizeof(out), &written) ==
        STRONGHOLD_GUEST_FRAME_DESTINATION_TOO_SMALL);
    assert(written == 0u);
}

static void test_rejects_zero_geometry(void)
{
    uint8_t arena[32] = {0}, out[16] = {0};
    StrongholdGuestMemory memory;
    assert(stronghold_guest_memory_init(&memory, arena, 0x5000u, sizeof(arena)));
    assert(stronghold_guest_frame_rgb565_to_rgba8(
        &memory, 0x5000u, 0u, 2u, 4u, out, sizeof(out), NULL) ==
        STRONGHOLD_GUEST_FRAME_INVALID);
}

int main(void)
{
    test_rgb565_primary_colours_and_padded_pitch();
    test_rgb565_native_upload_bytes_are_big_endian_and_tightly_packed();
    test_native_conversion_rejects_small_destination_and_out_of_bounds();
    test_rejects_short_pitch();
    test_rejects_out_of_bounds_surface();
    test_rejects_small_destination_and_resets_size();
    test_rejects_zero_geometry();
    puts("guest_frame: PASS");
    return 0;
}
