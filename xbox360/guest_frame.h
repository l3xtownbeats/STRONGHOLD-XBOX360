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
 * Convert a bounded DirectDraw RGB565 surface in the x86 guest arena to
 * tightly packed RGBA8 for the Xenos upload path. The source pitch is honored;
 * the pixel VA is never cast to a host pointer.
 *
 * The destination buffer must hold width * height * 4 bytes. Alpha is 255.
 */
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
