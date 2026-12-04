#include "xenia_headless_present.h"

#include <stddef.h>
#include <stdint.h>

#include "xsdk/gpu.h"

enum {
    STRONGHOLD_XENIA_PRESENT_WIDTH_ALIGNMENT = 32u,
    STRONGHOLD_XENIA_PRESENT_MAX_DIMENSION = 4096u
};

bool stronghold_xenia_present_open(StrongholdXeniaPresent *present,uint32_t width,uint32_t height)
{
    if (present == NULL || width == 0u || height == 0u ||
        width > STRONGHOLD_XENIA_PRESENT_MAX_DIMENSION ||
        height > STRONGHOLD_XENIA_PRESENT_MAX_DIMENSION ||
        (width % STRONGHOLD_XENIA_PRESENT_WIDTH_ALIGNMENT) != 0u ||
        width > UINT32_MAX / height / 4u)
        return false;
    const uint32_t bytes = xsdk_gpu_resolve_bytes(width, height);
    if (bytes == 0u || (bytes & 3u) != 0u)
        return false;
    *present = (StrongholdXeniaPresent){ 0 };
    present->buffer = xsdk_gpu_alloc(bytes);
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

bool stronghold_xenia_present_begin(StrongholdXeniaPresent *present,uint32_t *address,uint32_t timeout_ms)
{
    (void)timeout_ms;
    if (present == NULL || address == NULL || !present->open || present->frame_open)
        return false;
    /*
     * Xenia does not advance XSDK's GPU fence writeback word (xenosworks/xsdk
     * CLAUDE.md; xenia graphics_system.cc:181-205). This headless profile has
     * no scanout or CPU readback: resolves target this same buffer in GPU
     * command-stream order, and the CPU never mutates or reads it. One
     * persistent target is therefore safe here; retail still uses xsdk_present.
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
    /* No fence can prove queued resolves are done; retain until XEX process exit. */
    present->open = false;
    return true;
}
