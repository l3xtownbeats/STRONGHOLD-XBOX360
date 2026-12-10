#ifndef STRONGHOLD_GUEST_FRAME_H
#define STRONGHOLD_GUEST_FRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "guest_memory.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    STRONGHOLD_GUEST_FRAME_OK = 0,
    STRONGHOLD_GUEST_FRAME_INVALID,
    STRONGHOLD_GUEST_FRAME_SIZE_OVERFLOW,
    STRONGHOLD_GUEST_FRAME_SOURCE_OUT_OF_BOUNDS,
    STRONGHOLD_GUEST_FRAME_DESTINATION_TOO_SMALL
} StrongholdGuestFrameResult;

/*
 * Convert a bounded little-endian x86 DirectDraw RGB565 surface to tightly
 * packed big-endian 16-bit words for XSDK_FORMAT_R5G6B5 on Xenon. Pitch and
 * the complete guest address range are checked; a guest VA is never cast to
 * a host pointer. The original guest surface is not modified.
 */
StrongholdGuestFrameResult stronghold_guest_frame_rgb565_to_be16(
    const StrongholdGuestMemory *memory,
    uint32_t guest_pixels_va,
    uint32_t width,
    uint32_t height,
    uint32_t pitch_bytes,
    uint8_t *destination,
    size_t destination_capacity,
    size_t *written_bytes);

/* Reference RGBA8 conversion retained for host-side pixel differential tests.
 * The destination must hold width * height * 4 bytes; output alpha is 255. */
StrongholdGuestFrameResult stronghold_guest_frame_rgb565_to_rgba8(
    const StrongholdGuestMemory *memory,
    uint32_t guest_pixels_va,
    uint32_t width,
    uint32_t height,
    uint32_t pitch_bytes,
    uint8_t *destination,
    size_t destination_capacity,
    size_t *written_bytes);

#ifdef __cplusplus
}
#endif

#endif
