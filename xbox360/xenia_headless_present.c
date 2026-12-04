#include "xenia_headless_present.h"

#include <stddef.h>

#include "xsdk/gpu.h"

enum {
    STRONGHOLD_XENIA_PRESENT_BUFFERS = 2u,
    STRONGHOLD_XENIA_PRESENT_WIDTH_ALIGNMENT = 32u
};

bool stronghold_xenia_present_open(
    StrongholdXeniaPresent *present,
    uint32_t width,
    uint32_t height)
{
    if (present == NULL || width == 0u || height == 0u ||
        (width % STRONGHOLD_XENIA_PRESENT_WIDTH_ALIGNMENT) != 0u)
        return false;

    const uint32_t buffer_bytes = xsdk_gpu_resolve_bytes(width, height);
    if (buffer_bytes == 0u || (buffer_bytes & 3u) != 0u)
        return false;

    *present = (StrongholdXeniaPresent){ 0 };
    present->width = width;
    present->height = height;
    for (uint32_t index = 0u; index < STRONGHOLD_XENIA_PRESENT_BUFFERS; ++index) {
        present->buffers[index] = xsdk_gpu_alloc(buffer_bytes);
        if (present->buffers[index] == NULL) {
            for (uint32_t allocated = 0u; allocated < index; ++allocated)
                xsdk_gpu_free(present->buffers[allocated]);
            *present = (StrongholdXeniaPresent){ 0 };
            return false;
        }
        present->addresses[index] = xsdk_gpu_address(present->buffers[index]);
    }

    present->open = true;
    return true;
}

bool stronghold_xenia_present_begin(
    StrongholdXeniaPresent *present,
    uint32_t *address,
    uint32_t timeout_ms)
{
    if (present == NULL || address == NULL || !present->open || present->frame_open)
        return false;

    const uint32_t index = present->next_frame % STRONGHOLD_XENIA_PRESENT_BUFFERS;
    /* Xenia does not advance XSDK fence writeback; GPU commands remain ordered. */
    (void)timeout_ms;

    *address = present->addresses[index];
    present->active_index = index;
    present->frame_open = true;
    return true;
}

bool stronghold_xenia_present_end(StrongholdXeniaPresent *present)
{
    if (present == NULL || !present->open || !present->frame_open)
        return false;

    present->next_frame += 1u;
    present->frame_open = false;
    return true;
}

bool stronghold_xenia_present_close(StrongholdXeniaPresent *present)
{
    if (present == NULL || !present->open || present->frame_open)
        return false;

    /* Xenia cannot signal completion; retain both targets until process exit. */
    present->open = false;
    return true;
}
