#include "win32_seh.h"

#include <string.h>

#include "guest_memory.h"

StrongholdWin32SehWalkResult stronghold_win32_seh_walk_registration_chain(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehRegistrationRecord *records,
    size_t record_capacity,
    size_t *record_count)
{
    StrongholdWin32SehRegistrationRecord snapshot[
        STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES];
    size_t count = 0u;
    uint32_t frame_va = 0u;
    uint32_t stack_base = 0u;
    uint32_t stack_limit = 0u;

    if (record_count == NULL)
        return STRONGHOLD_WIN32_SEH_WALK_INVALID;
    *record_count = 0u;
    if (cpu == NULL || cpu->memory == NULL ||
        (record_capacity != 0u && records == NULL))
        return STRONGHOLD_WIN32_SEH_WALK_INVALID;

    if (!stronghold_x86_fs_read32(cpu, 0u, &frame_va) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_BASE_OFFSET,
            &stack_base) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_LIMIT_OFFSET,
            &stack_limit))
        return STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION;

    if (stack_base == 0u || stack_limit == 0u ||
        stack_limit >= stack_base ||
        (stack_base & 3u) != 0u || (stack_limit & 3u) != 0u ||
        cpu->esp < stack_limit || cpu->esp > stack_base)
        return STRONGHOLD_WIN32_SEH_WALK_STACK_BOUNDS_UNAVAILABLE;

    while (frame_va != STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END) {
        if (count >= STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES)
            return STRONGHOLD_WIN32_SEH_WALK_TOO_DEEP;
        if (frame_va == 0u || (frame_va & 3u) != 0u)
            return STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN;
        if (frame_va < stack_limit ||
            (uint64_t)frame_va + 2u * sizeof(uint32_t) > stack_base)
            return STRONGHOLD_WIN32_SEH_WALK_FRAME_OUTSIDE_STACK;
        if (!stronghold_guest_memory_contains(
                cpu->memory, frame_va, 2u * sizeof(uint32_t))) {
            cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
            return STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION;
        }

        for (size_t i = 0u; i < count; ++i) {
            if (snapshot[i].guest_va == frame_va)
                return STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN;
        }

        uint32_t next_va = 0u;
        uint32_t handler_va = 0u;
        if (!stronghold_guest_read32(cpu->memory, frame_va, &next_va) ||
            !stronghold_guest_read32(
                cpu->memory, frame_va + sizeof(uint32_t), &handler_va)) {
            cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
            return STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION;
        }

        if (handler_va == 0u ||
            handler_va == STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END) {
            return STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN;
        }
        if (!stronghold_guest_memory_contains(
                cpu->memory, handler_va, 1u)) {
            cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
            return STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION;
        }

        if (next_va != STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END &&
            ((next_va & 3u) != 0u ||
             (uint64_t)next_va <
                 (uint64_t)frame_va + 2u * sizeof(uint32_t))) {
            /* A successor may not overlap this 8-byte {Next, Handler} record. */
            return STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN;
        }

        snapshot[count++] = (StrongholdWin32SehRegistrationRecord){
            .guest_va = frame_va,
            .next_guest_va = next_va,
            .handler_guest_va = handler_va
        };
        frame_va = next_va;
    }

    *record_count = count;
    if (record_capacity < count)
        return STRONGHOLD_WIN32_SEH_WALK_CAPACITY;
    if (count != 0u)
        memcpy(records, snapshot, count * sizeof(snapshot[0]));
    return STRONGHOLD_WIN32_SEH_WALK_OK;
}
