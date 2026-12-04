#include "xenia_headless_present.h"

#include <stddef.h>
#include <stdint.h>

#include "xsdk/gpu.h"

enum {
    STRONGHOLD_XENIA_PRESENT_WIDTH_ALIGNMENT = 32u,
    STRONGHOLD_XENIA_PRESENT_MAX_DIMENSION = 4096u
};

bool stronghold_xenia_present_open(
    StrongholdXeniaPresent *present,
    uint32_t width,
    uint32_t height)
{
    if (present == NULL || width == 0u || height == 0u ||
        width > STRONGHOLD_XENIA_PRESENT_MAX_DIMENSION ||
        height > STRONGHOLD_XENIA_PRESENT_MAX_DIMENSION ||
        (width % STRONGHOLD_XENIA_PRESENT_WIDTH_ALIGNMENT) != 0u ||
        width > UINT32_MAX / height / 4u)
        return false;

    const uint32_t buffer_bytes = xsdk_gpu_resolve_bytes(width, height);
    if (buffer_bytes == 0u || (buffer_bytes & 3u) != 0u)
        return false;

    *present = (StrongholdXeniaPresent){ 0 };
    present->buffer = xsdk_gpu_alloc(buffer_bytes);
    if (present->buffer == NULL)
        return false;

    present->address = xsdk_gpu_address(present->buffer);
    if (present->address == 0u) {
        xsdk_gpu_free(present->buffer);
        *present = (StrongholdXeniaPresent){ 0 };
        return false;
    }

    present->width = width;
    present->height = height;
    present->open = true;
    return true;
}

bool stronghold_xenia_present_begin(
    StrongholdXeniaPresent *present,
    uint32_t *address,
    uint32_t timeout_ms)
{
    (void)timeout_ms;
    if (present == NULL || address == NULL || !present->open || present->frame_open)
        return false;

    /*
     * Xenia's GPU register readback does not advance the XSDK fence writeback
     * word (xenosworks/xsdk CLAUDE.md; xenia graphics_system.cc:181-205).
     * This headless profile has no scanout or CPU readback: every frame queues
     * its resolve to this same target, in GPU command-stream order. The CPU
     * never mutates or reads the target, so a single persistent target is safe
     * here and avoids a fence wait Xenia cannot model. Retail presentation
     * continues to use xsdk_present_* and its normal fence discipline.
     */
    *address = present->address;
    present->frame_open = true;
    return true;
}

bool stronghold_xenia_present_end(StrongholdXeniaPresent *present)
{
    if (present == NULL || !present->open || !present->frame_open)
        return false;

    present->frame_open = false;
    return true;
}

bool stronghold_xenia_present_close(StrongholdXeniaPresent *present)
{
    if (present == NULL || !present->open || present->frame_open)
        return false;

    /*
     * Do not free the target: without a fence completion signal Xenia cannot
     * prove that queued resolves have stopped reading/writing it. The Xenia
     * diagnostic XEX retains GPU allocations until process teardown.
     */
    present->open = false;
    return true;
}
