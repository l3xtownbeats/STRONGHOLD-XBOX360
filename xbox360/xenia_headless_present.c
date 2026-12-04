#include "xenia_headless_present.h"

#include <stddef.h>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"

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
    uint32_t timeout_ms,
    uint32_t *failure_status)
{
    if (failure_status != NULL)
        *failure_status = (uint32_t)STATUS_UNSUCCESSFUL;
    if (present == NULL || address == NULL || !present->open || present->frame_open)
        return false;

    const uint32_t index = present->next_frame % STRONGHOLD_XENIA_PRESENT_BUFFERS;
    if (present->fence_pending[index]) {
        const NTSTATUS status = xsdk_gpu_wait(present->fences[index], timeout_ms);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write(
                "XENIA_PRESENT_FENCE_WAIT_FAIL buffer=%u fence=%u timeout_ms=%u status=0x%08X",
                (unsigned)index,
                (unsigned)present->fences[index],
                (unsigned)timeout_ms,
                (unsigned)status);
            if (failure_status != NULL)
                *failure_status = (uint32_t)status;
            return false;
        }
        present->fence_pending[index] = false;
    }

    *address = present->addresses[index];
    present->active_index = index;
    present->frame_open = true;
    if (failure_status != NULL)
        *failure_status = (uint32_t)STATUS_SUCCESS;
    return true;
}

bool stronghold_xenia_present_end(StrongholdXeniaPresent *present)
{
    if (present == NULL || !present->open || !present->frame_open)
        return false;

    present->fences[present->active_index] = xsdk_gpu_fence();
    present->fence_pending[present->active_index] = true;
    present->next_frame += 1u;
    present->frame_open = false;
    return true;
}

bool stronghold_xenia_present_close(StrongholdXeniaPresent *present)
{
    if (present == NULL || !present->open || present->frame_open)
        return false;

    for (uint32_t index = 0u; index < STRONGHOLD_XENIA_PRESENT_BUFFERS; ++index) {
        if (present->fence_pending[index]) {
            const NTSTATUS status = xsdk_gpu_wait(present->fences[index], 1000u);
            if (!NT_SUCCESS(status)) {
                xsdk_log_write(
                    "XENIA_PRESENT_CLOSE_FENCE_FAIL buffer=%u fence=%u timeout_ms=1000 status=0x%08X",
                    (unsigned)index,
                    (unsigned)present->fences[index],
                    (unsigned)status);
                return false;
            }
        }
    }
    for (uint32_t index = 0u; index < STRONGHOLD_XENIA_PRESENT_BUFFERS; ++index)
        xsdk_gpu_free(present->buffers[index]);
    *present = (StrongholdXeniaPresent){ 0 };
    return true;
}
