#include "xenia_headless_present.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"

enum { TEST_BUFFER_BYTES = 4096u, TEST_BUFFER_WORDS = TEST_BUFFER_BYTES / 4u };

static uint32_t memory[2][TEST_BUFFER_WORDS];
static uint32_t allocations;
static uint32_t frees;
static uint32_t waits;
static uint32_t next_fence;
static uint32_t last_wait_fence;
static uint32_t fail_allocation_at = UINT32_MAX;
static NTSTATUS wait_status = STATUS_SUCCESS;

volatile uint32_t *xsdk_gpu_alloc(uint32_t size_bytes)
{
    if (size_bytes > TEST_BUFFER_BYTES || allocations == fail_allocation_at ||
        allocations >= 2u)
        return NULL;
    return memory[allocations++];
}

void xsdk_gpu_free(volatile uint32_t *buffer)
{
    assert(buffer == memory[0] || buffer == memory[1]);
    ++frees;
}

uint32_t xsdk_gpu_address(volatile const uint32_t *buffer)
{
    if (buffer == memory[0])
        return 0x10000u;
    if (buffer == memory[1])
        return 0x11000u;
    return 0u;
}

uint32_t xsdk_gpu_resolve_bytes(uint32_t width, uint32_t height)
{
    return width * height * 4u;
}

uint32_t xsdk_gpu_fence(void)
{
    return ++next_fence;
}

NTSTATUS xsdk_gpu_wait(uint32_t fence, uint32_t timeout_ms)
{
    assert(timeout_ms > 0u);
    ++waits;
    last_wait_fence = fence;
    return wait_status;
}

static void reset_mocks(void)
{
    allocations = 0u;
    frees = 0u;
    waits = 0u;
    next_fence = 0u;
    last_wait_fence = 0u;
    fail_allocation_at = UINT32_MAX;
    wait_status = STATUS_SUCCESS;
}

static void test_double_buffering_reuses_only_completed_gpu_buffers(void)
{
    reset_mocks();
    StrongholdXeniaPresent present = { 0 };
    assert(stronghold_xenia_present_open(&present, 32u, 32u));
    assert(allocations == 2u && present.open);

    uint32_t address = 0u;
    uint32_t failure_status = 0u;
    assert(stronghold_xenia_present_begin(&present, &address, 100u, &failure_status));
    assert(failure_status == (uint32_t)STATUS_SUCCESS);
    assert(address == 0x10000u);
    assert(stronghold_xenia_present_end(&present));

    /* The second buffer permits one frame in flight without forcing a CPU stall. */
    assert(stronghold_xenia_present_begin(&present, &address, 100u, &failure_status));
    assert(failure_status == (uint32_t)STATUS_SUCCESS);
    assert(address == 0x11000u && waits == 0u);
    assert(stronghold_xenia_present_end(&present));

    /* A fence timeout is propagated without advancing or opening the frame. */
    wait_status = STATUS_IO_TIMEOUT;
    assert(!stronghold_xenia_present_begin(&present, &address, 100u, &failure_status));
    assert(failure_status == (uint32_t)STATUS_IO_TIMEOUT);
    assert(waits == 1u && last_wait_fence == 1u);
    assert(!present.frame_open && present.next_frame == 2u);
    wait_status = STATUS_SUCCESS;

    assert(stronghold_xenia_present_begin(&present, &address, 100u, &failure_status));
    assert(failure_status == (uint32_t)STATUS_SUCCESS);
    assert(address == 0x10000u && waits == 2u);
    assert(stronghold_xenia_present_end(&present));

    assert(stronghold_xenia_present_begin(&present, &address, 100u, &failure_status));
    assert(failure_status == (uint32_t)STATUS_SUCCESS);
    assert(address == 0x11000u && waits == 3u && last_wait_fence == 2u);
    assert(stronghold_xenia_present_end(&present));

    assert(stronghold_xenia_present_close(&present));
    assert(waits == 5u && frees == 2u);
    assert(!present.open && allocations == 2u);
}

static void test_rejects_invalid_shape_and_failed_allocation(void)
{
    reset_mocks();
    StrongholdXeniaPresent present = { 0 };
    assert(!stronghold_xenia_present_open(&present, 31u, 32u));
    assert(allocations == 0u);

    fail_allocation_at = 1u;
    assert(!stronghold_xenia_present_open(&present, 32u, 32u));
    assert(allocations == 1u && frees == 1u && !present.open);
}

static void test_failure_status_is_initialized_for_invalid_state(void)
{
    reset_mocks();
    uint32_t address = 0u;
    uint32_t failure_status = (uint32_t)STATUS_SUCCESS;
    assert(!stronghold_xenia_present_begin(NULL, &address, 100u, &failure_status));
    assert(failure_status == (uint32_t)STATUS_UNSUCCESSFUL);
}

int main(void)
{
    test_double_buffering_reuses_only_completed_gpu_buffers();
    test_rejects_invalid_shape_and_failed_allocation();
    test_failure_status_is_initialized_for_invalid_state();
    puts("PASS: Xenia offscreen presenter propagates fence status and fences before buffer reuse");
    return 0;
}
