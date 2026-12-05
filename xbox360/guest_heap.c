#include "guest_heap.h"

#include <string.h>

static bool heap_valid(const StrongholdGuestHeap *heap)
{
    return heap != NULL && heap->memory != NULL &&
        heap->memory->bytes != NULL && heap->blocks != NULL &&
        heap->block_count != 0u &&
        heap->block_count <= heap->block_capacity;
}

static bool power_of_two(uint32_t value)
{
    return value != 0u && (value & (value - 1u)) == 0u;
}

static uint8_t *guest_bytes(StrongholdGuestMemory *memory,
                            uint32_t address, uint32_t size)
{
    if (memory == NULL || memory->bytes == NULL ||
        address < memory->guest_base)
        return NULL;
    const uint64_t offset = (uint64_t)address - memory->guest_base;
    if (offset > memory->size || size > memory->size - (size_t)offset)
        return NULL;
    return memory->bytes + (size_t)offset;
}

bool stronghold_guest_heap_init(
    StrongholdGuestHeap *heap,
    StrongholdGuestMemory *memory,
    uint32_t guest_base,
    uint32_t size,
    StrongholdGuestHeapBlock *block_storage,
    size_t block_capacity)
{
    if (heap == NULL || memory == NULL || memory->bytes == NULL ||
        block_storage == NULL || block_capacity == 0u || size == 0u ||
        guest_base < memory->guest_base ||
        (uint64_t)guest_base + size > UINT64_C(0x100000000))
        return false;
    const uint64_t offset = (uint64_t)guest_base - memory->guest_base;
    if (offset > memory->size || size > memory->size - (size_t)offset)
        return false;

    heap->memory = memory;
    heap->guest_base = guest_base;
    heap->size = size;
    heap->blocks = block_storage;
    heap->block_count = 1u;
    heap->block_capacity = block_capacity;
    heap->blocks[0].guest_base = guest_base;
    heap->blocks[0].size = size;
    heap->blocks[0].free = true;
    return true;
}

bool stronghold_guest_heap_alloc(
    StrongholdGuestHeap *heap,
    uint32_t size,
    uint32_t alignment,
    uint32_t *guest_address)
{
    if (!heap_valid(heap) || size == 0u || guest_address == NULL ||
        !power_of_two(alignment))
        return false;

    for (size_t i = 0u; i < heap->block_count; ++i) {
        StrongholdGuestHeapBlock current = heap->blocks[i];
        if (!current.free)
            continue;
        const uint64_t aligned64 =
            ((uint64_t)current.guest_base + alignment - 1u) &
            ~((uint64_t)alignment - 1u);
        if (aligned64 > UINT32_MAX)
            continue;
        const uint32_t aligned = (uint32_t)aligned64;
        const uint64_t prefix64 = aligned64 - current.guest_base;
        const uint64_t required = prefix64 + size;
        if (required > current.size)
            continue;
        const uint32_t prefix = (uint32_t)prefix64;
        const uint32_t suffix =
            current.size - prefix - size;
        const size_t pieces = 1u + (prefix != 0u ? 1u : 0u) +
                              (suffix != 0u ? 1u : 0u);
        const size_t extra = pieces - 1u;
        if (extra > heap->block_capacity - heap->block_count)
            continue;

        memmove(&heap->blocks[i + pieces], &heap->blocks[i + 1u],
                (heap->block_count - i - 1u) * sizeof(heap->blocks[0]));
        size_t out = i;
        if (prefix != 0u) {
            heap->blocks[out].guest_base = current.guest_base;
            heap->blocks[out].size = prefix;
            heap->blocks[out].free = true;
            ++out;
        }
        heap->blocks[out].guest_base = aligned;
        heap->blocks[out].size = size;
        heap->blocks[out].free = false;
        ++out;
        if (suffix != 0u) {
            heap->blocks[out].guest_base = aligned + size;
            heap->blocks[out].size = suffix;
            heap->blocks[out].free = true;
        }
        heap->block_count += extra;
        *guest_address = aligned;
        return true;
    }
    return false;
}

bool stronghold_guest_heap_free(
    StrongholdGuestHeap *heap,
    uint32_t guest_address)
{
    if (!heap_valid(heap))
        return false;
    size_t index = heap->block_count;
    for (size_t i = 0u; i < heap->block_count; ++i) {
        if (heap->blocks[i].guest_base == guest_address) {
            index = i;
            break;
        }
    }
    if (index == heap->block_count || heap->blocks[index].free)
        return false;

    heap->blocks[index].free = true;
    if (index > 0u && heap->blocks[index - 1u].free) {
        heap->blocks[index - 1u].size += heap->blocks[index].size;
        memmove(&heap->blocks[index], &heap->blocks[index + 1u],
                (heap->block_count - index - 1u) * sizeof(heap->blocks[0]));
        --heap->block_count;
        --index;
    }
    if (index + 1u < heap->block_count && heap->blocks[index + 1u].free) {
        heap->blocks[index].size += heap->blocks[index + 1u].size;
        memmove(&heap->blocks[index + 1u], &heap->blocks[index + 2u],
                (heap->block_count - index - 2u) * sizeof(heap->blocks[0]));
        --heap->block_count;
    }
    return true;
}

bool stronghold_guest_heap_realloc(
    StrongholdGuestHeap *heap,
    uint32_t guest_address,
    uint32_t new_size,
    uint32_t alignment,
    uint32_t *new_guest_address)
{
    if (!heap_valid(heap) || new_guest_address == NULL ||
        !power_of_two(alignment) || new_size == 0u)
        return false;

    size_t index = heap->block_count;
    for (size_t i = 0u; i < heap->block_count; ++i) {
        if (heap->blocks[i].guest_base == guest_address &&
            !heap->blocks[i].free) {
            index = i;
            break;
        }
    }
    if (index == heap->block_count)
        return false;

    StrongholdGuestHeapBlock *const block = &heap->blocks[index];
    const uint32_t old_size = block->size;
    const bool current_aligned =
        (guest_address & (alignment - 1u)) == 0u;
    if (new_size <= old_size && current_aligned) {
        const uint32_t tail = old_size - new_size;
        if (tail != 0u && heap->block_count < heap->block_capacity) {
            if (index + 1u < heap->block_count &&
                heap->blocks[index + 1u].free) {
                heap->blocks[index + 1u].guest_base += tail;
                heap->blocks[index + 1u].size += tail;
            } else {
                memmove(&heap->blocks[index + 2u], &heap->blocks[index + 1u],
                        (heap->block_count - index - 1u) *
                        sizeof(heap->blocks[0]));
                heap->blocks[index + 1u].guest_base = guest_address + new_size;
                heap->blocks[index + 1u].size = tail;
                heap->blocks[index + 1u].free = true;
                ++heap->block_count;
            }
            block->size = new_size;
        }
        *new_guest_address = guest_address;
        return true;
    }

    if (new_size > old_size && current_aligned &&
        index + 1u < heap->block_count && heap->blocks[index + 1u].free) {
        StrongholdGuestHeapBlock *const next = &heap->blocks[index + 1u];
        const uint64_t combined = (uint64_t)old_size + next->size;
        if (combined >= new_size) {
            const uint32_t consumed = new_size - old_size;
            if (consumed == next->size) {
                memmove(next, next + 1u,
                        (heap->block_count - index - 2u) *
                        sizeof(heap->blocks[0]));
                --heap->block_count;
            } else {
                next->guest_base += consumed;
                next->size -= consumed;
            }
            block->size = new_size;
            *new_guest_address = guest_address;
            return true;
        }
    }

    uint32_t replacement = 0u;
    if (!stronghold_guest_heap_alloc(heap, new_size, alignment, &replacement))
        return false;
    const uint32_t copy_size = old_size < new_size ? old_size : new_size;
    uint8_t *const source = guest_bytes(heap->memory, guest_address, copy_size);
    uint8_t *const destination = guest_bytes(heap->memory, replacement, copy_size);
    if (source == NULL || destination == NULL) {
        (void)stronghold_guest_heap_free(heap, replacement);
        return false;
    }
    memmove(destination, source, copy_size);
    if (!stronghold_guest_heap_free(heap, guest_address)) {
        (void)stronghold_guest_heap_free(heap, replacement);
        return false;
    }
    *new_guest_address = replacement;
    return true;
}

bool stronghold_guest_heap_size(
    const StrongholdGuestHeap *heap,
    uint32_t guest_address,
    uint32_t *allocation_size)
{
    if (!heap_valid(heap) || allocation_size == NULL)
        return false;
    for (size_t i = 0u; i < heap->block_count; ++i) {
        if (heap->blocks[i].guest_base == guest_address &&
            !heap->blocks[i].free) {
            *allocation_size = heap->blocks[i].size;
            return true;
        }
    }
    return false;
}
