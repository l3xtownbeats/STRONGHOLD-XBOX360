#ifndef STRONGHOLD_GUEST_HEAP_H
#define STRONGHOLD_GUEST_HEAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "guest_memory.h"

typedef struct {
    uint32_t guest_base;
    uint32_t size;
    bool free;
} StrongholdGuestHeapBlock;

typedef struct {
    StrongholdGuestMemory *memory;
    uint32_t guest_base;
    uint32_t size;
    StrongholdGuestHeapBlock *blocks;
    size_t block_count;
    size_t block_capacity;
} StrongholdGuestHeap;

/* Fixed-capacity first-fit allocator over a bounded guest VA range.
 * Metadata is host-owned; allocated addresses are guest VAs, never host ptrs. */
bool stronghold_guest_heap_init(
    StrongholdGuestHeap *heap,
    StrongholdGuestMemory *memory,
    uint32_t guest_base,
    uint32_t size,
    StrongholdGuestHeapBlock *block_storage,
    size_t block_capacity);

bool stronghold_guest_heap_alloc(
    StrongholdGuestHeap *heap,
    uint32_t size,
    uint32_t alignment,
    uint32_t *guest_address);

bool stronghold_guest_heap_free(
    StrongholdGuestHeap *heap,
    uint32_t guest_address);

bool stronghold_guest_heap_realloc(
    StrongholdGuestHeap *heap,
    uint32_t guest_address,
    uint32_t new_size,
    uint32_t alignment,
    uint32_t *new_guest_address);

bool stronghold_guest_heap_size(
    const StrongholdGuestHeap *heap,
    uint32_t guest_address,
    uint32_t *allocation_size);

#endif
