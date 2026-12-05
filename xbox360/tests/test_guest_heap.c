#include "guest_heap.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t arena[0x5000] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdGuestHeap heap;
    StrongholdGuestHeapBlock blocks[32];
    uint32_t a = 0u, b = 0u, c = 0u, size = 0u, resized = 0u;

    assert(stronghold_guest_memory_init(&memory, arena, 0x100000u,
                                        sizeof(arena)));
    assert(stronghold_guest_heap_init(&heap, &memory, 0x100400u, 0x3000u,
                                      blocks, 32u));
    assert(stronghold_guest_heap_alloc(&heap, 100u, 16u, &a));
    assert((a & 15u) == 0u);
    assert(stronghold_guest_heap_alloc(&heap, 128u, 4096u, &b));
    assert((b & 4095u) == 0u);
    assert(stronghold_guest_heap_size(&heap, a, &size) && size == 100u);
    assert(!stronghold_guest_heap_free(&heap, a + 1u));
    assert(stronghold_guest_write32(&memory, a, 0xAABBCCDDu));

    assert(stronghold_guest_heap_realloc(&heap, a, 200u, 16u, &resized));
    assert(stronghold_guest_read32(&memory, resized, &size));
    assert(size == 0xAABBCCDDu);
    assert(stronghold_guest_heap_size(&heap, resized, &size) && size == 200u);
    assert(stronghold_guest_heap_realloc(&heap, resized, 64u, 4096u, &c));
    assert(c != resized && (c & 4095u) == 0u);
    assert(stronghold_guest_read32(&memory, c, &size));
    assert(size == 0xAABBCCDDu);
    assert(stronghold_guest_heap_size(&heap, c, &size) && size == 64u);

    assert(stronghold_guest_heap_free(&heap, b));
    assert(stronghold_guest_heap_free(&heap, c));
    assert(!stronghold_guest_heap_free(&heap, c));
    assert(heap.block_count == 1u);
    assert(heap.blocks[0].free && heap.blocks[0].size == 0x3000u);

    assert(stronghold_guest_heap_alloc(&heap, 0x3000u, 1u, &a));
    assert(a == 0x100400u);
    assert(!stronghold_guest_heap_alloc(&heap, 1u, 3u, &b));
    assert(!stronghold_guest_heap_init(NULL, &memory, 0x100400u, 0x3000u,
                                       blocks, 32u));
    assert(!stronghold_guest_heap_init(&heap, &memory, 0x0FFF00u, 0x3000u,
                                       blocks, 32u));
    puts("guest_heap: PASS");
    return 0;
}
