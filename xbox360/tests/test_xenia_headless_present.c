#include "xenia_headless_present.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"

enum { TEST_BUFFER_BYTES = 4096u, TEST_BUFFER_WORDS = TEST_BUFFER_BYTES / 4u };

static uint32_t memory[2][TEST_BUFFER_WORDS];
static uint32_t allocations, frees, waits, next_fence;
static uint32_t fail_allocation_at = UINT32_MAX;
static NTSTATUS wait_status = STATUS_SUCCESS;

volatile uint32_t *xsdk_gpu_alloc(uint32_t size_bytes)
{
    if (size_bytes > TEST_BUFFER_BYTES || allocations == fail_allocation_at || allocations >= 2u)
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
    if (buffer == memory[0]) return 0x10000u;
    if (buffer == memory[1]) return 0x11000u;
    return 0u;
}
uint32_t xsdk_gpu_resolve_bytes(uint32_t width, uint32_t height)
{
    return width * height * 4u;
}
uint32_t xsdk_gpu_fence(void) { return ++next_fence; }
NTSTATUS xsdk_gpu_wait(uint32_t fence, uint32_t timeout_ms)
{
    (void)fence; (void)timeout_ms; ++waits; return wait_status;
}
static void reset_mocks(void)
{
    allocations = frees = waits = next_fence = 0u;
    fail_allocation_at = UINT32_MAX;
    wait_status = STATUS_SUCCESS;
}
static void test_two_buffer_ring_never_uses_unsupported_xenia_fences(void)
{
    reset_mocks();
    StrongholdXeniaPresent present = { 0 };
    assert(stronghold_xenia_present_open(&present, 32u, 32u));
    assert(allocations == 2u && present.open);
    uint32_t address = 0u;
    for (uint32_t frame = 0u; frame < 1000u; ++frame) {
        assert(stronghold_xenia_present_begin(&present, &address, 100u));
        assert(address == ((frame & 1u) ? 0x11000u : 0x10000u));
        assert(stronghold_xenia_present_end(&present));
    }
    assert(waits == 0u && next_fence == 0u);
    assert(stronghold_xenia_present_close(&present));
    assert(!present.open && !present.frame_open);
    assert(allocations == 2u && frees == 0u);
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
int main(void)
{
    test_two_buffer_ring_never_uses_unsupported_xenia_fences();
    test_rejects_invalid_shape_and_failed_allocation();
    puts("PASS: Xenia two-buffer ring avoids unsupported fence waits and retains GPU targets");
    return 0;
}
