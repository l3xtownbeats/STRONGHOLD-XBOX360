#include "xenia_headless_present.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "xsdk/gpu.h"

enum { TEST_BUFFER_BYTES = 4096u, TEST_BUFFER_WORDS = TEST_BUFFER_BYTES / 4u };

static uint32_t memory[TEST_BUFFER_WORDS];
static uint32_t allocations;
static uint32_t frees;
static uint32_t fail_allocation;
static uint32_t zero_address;

volatile uint32_t *xsdk_gpu_alloc(uint32_t size_bytes)
{
    if (size_bytes > TEST_BUFFER_BYTES || allocations != 0u || fail_allocation != 0u)
        return NULL;
    ++allocations;
    return memory;
}

void xsdk_gpu_free(volatile uint32_t *buffer)
{
    assert(buffer == memory);
    ++frees;
}

uint32_t xsdk_gpu_address(volatile const uint32_t *buffer)
{
    assert(buffer == memory);
    return zero_address != 0u ? 0u : 0x10000u;
}

uint32_t xsdk_gpu_resolve_bytes(uint32_t width, uint32_t height)
{
    return width * height * 4u;
}

static void reset_mocks(void)
{
    allocations = 0u;
    frees = 0u;
    fail_allocation = 0u;
    zero_address = 0u;
}

static void test_single_persistent_target_never_waits_on_xenia_fences(void)
{
    reset_mocks();
    StrongholdXeniaPresent present = { 0 };
    assert(stronghold_xenia_present_open(&present, 32u, 32u));
    assert(allocations == 1u && frees == 0u && present.open);

    uint32_t address = 0u;
    for (uint32_t frame = 0u; frame < 1000u; ++frame) {
        assert(stronghold_xenia_present_begin(&present, &address, 100u));
        assert(address == 0x10000u);
        assert(!stronghold_xenia_present_begin(&present, &address, 100u));
        assert(stronghold_xenia_present_end(&present));
        assert(!stronghold_xenia_present_end(&present));
    }

    assert(stronghold_xenia_present_close(&present));
    assert(!present.open && !present.frame_open);
    assert(present.buffer == memory);
    assert(allocations == 1u && frees == 0u);
}

static void test_rejects_invalid_dimensions_and_failed_target(void)
{
    reset_mocks();
    StrongholdXeniaPresent present = { 0 };
    assert(!stronghold_xenia_present_open(&present, 31u, 32u));
    assert(!stronghold_xenia_present_open(&present, 32u, 0u));
    assert(!stronghold_xenia_present_open(&present, 8192u, 32u));
    assert(allocations == 0u);

    fail_allocation = 1u;
    assert(!stronghold_xenia_present_open(&present, 32u, 32u));
    assert(allocations == 0u && frees == 0u);

    fail_allocation = 0u;
    zero_address = 1u;
    assert(!stronghold_xenia_present_open(&present, 32u, 32u));
    assert(allocations == 1u && frees == 1u);
    assert(!present.open && present.buffer == NULL);
}

int main(void)
{
    test_single_persistent_target_never_waits_on_xenia_fences();
    test_rejects_invalid_dimensions_and_failed_target();
    puts("PASS: Xenia headless presenter reuses one ordered GPU target without unsupported fence waits");
    return 0;
}
