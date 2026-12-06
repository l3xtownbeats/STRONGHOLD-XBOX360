#include "win32_seh.h"

#include <string.h>

#include "guest_memory.h"

static void put_u32le(uint8_t *bytes, size_t offset, uint32_t value)
{
    bytes[offset + 0u] = (uint8_t)value;
    bytes[offset + 1u] = (uint8_t)(value >> 8);
    bytes[offset + 2u] = (uint8_t)(value >> 16);
    bytes[offset + 3u] = (uint8_t)(value >> 24);
}

static void build_x86_context(
    const StrongholdX86CpuState *cpu,
    uint8_t context[STRONGHOLD_WIN32_X86_CONTEXT_BYTES])
{
    memset(context, 0, STRONGHOLD_WIN32_X86_CONTEXT_BYTES);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_FLAGS_OFFSET,
              STRONGHOLD_WIN32_X86_CONTEXT_GUEST_FLAGS);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_SEG_GS_OFFSET,
              cpu->segment[4]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_SEG_FS_OFFSET,
              cpu->segment[3]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_SEG_ES_OFFSET,
              cpu->segment[2]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_SEG_DS_OFFSET,
              cpu->segment[1]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_EDI_OFFSET,
              cpu->gpr[STRONGHOLD_X86_EDI]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_ESI_OFFSET,
              cpu->gpr[STRONGHOLD_X86_ESI]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_EBX_OFFSET,
              cpu->gpr[STRONGHOLD_X86_EBX]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_EDX_OFFSET,
              cpu->gpr[STRONGHOLD_X86_EDX]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_ECX_OFFSET,
              cpu->gpr[STRONGHOLD_X86_ECX]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_EAX_OFFSET,
              cpu->gpr[STRONGHOLD_X86_EAX]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_EBP_OFFSET,
              cpu->gpr[STRONGHOLD_X86_EBP]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_EIP_OFFSET, cpu->eip);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_SEG_CS_OFFSET,
              cpu->segment[0]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_EFLAGS_OFFSET,
              stronghold_x86_eflags_pack(cpu));
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_ESP_OFFSET,
              cpu->gpr[STRONGHOLD_X86_ESP]);
    put_u32le(context, STRONGHOLD_WIN32_X86_CONTEXT_SEG_SS_OFFSET,
              cpu->segment[5]);
}

StrongholdWin32SehMaterializeResult
stronghold_win32_seh_materialize_exception_state(
    StrongholdX86CpuState *cpu,
    uint32_t exception_record_guest_va,
    uint32_t context_guest_va,
    uint32_t exception_code,
    uint32_t exception_flags,
    uint32_t nested_record_guest_va,
    uint32_t exception_address,
    uint32_t parameter_count,
    const uint32_t *exception_information)
{
    uint8_t record[STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES] = { 0u };
    uint8_t context[STRONGHOLD_WIN32_X86_CONTEXT_BYTES];
    const uint64_t record_end =
        (uint64_t)exception_record_guest_va + sizeof(record);
    const uint64_t context_end =
        (uint64_t)context_guest_va + sizeof(context);
    const uint64_t nested_record_end =
        (uint64_t)nested_record_guest_va + sizeof(record);

    if (cpu == NULL || cpu->memory == NULL ||
        parameter_count > STRONGHOLD_WIN32_EXCEPTION_MAXIMUM_PARAMETERS ||
        (parameter_count != 0u && exception_information == NULL) ||
        (exception_record_guest_va & 3u) != 0u ||
        (context_guest_va & 3u) != 0u ||
        (nested_record_guest_va != 0u && (nested_record_guest_va & 3u) != 0u))
        return STRONGHOLD_WIN32_SEH_MATERIALIZE_INVALID;

    if (record_end > UINT64_C(0x100000000) ||
        context_end > UINT64_C(0x100000000) ||
        (nested_record_guest_va != 0u &&
         nested_record_end > UINT64_C(0x100000000)) ||
        !stronghold_guest_memory_contains(
            cpu->memory, exception_record_guest_va, sizeof(record)) ||
        !stronghold_guest_memory_contains(
            cpu->memory, context_guest_va, sizeof(context)) ||
        (nested_record_guest_va != 0u &&
         !stronghold_guest_memory_contains(
            cpu->memory, nested_record_guest_va, sizeof(record))))
        return STRONGHOLD_WIN32_SEH_MATERIALIZE_ACCESS_VIOLATION;

    if (((uint64_t)exception_record_guest_va < context_end &&
         (uint64_t)context_guest_va < record_end) ||
        (nested_record_guest_va != 0u &&
         ((uint64_t)nested_record_guest_va < record_end &&
          (uint64_t)exception_record_guest_va < nested_record_end)) ||
        (nested_record_guest_va != 0u &&
         ((uint64_t)nested_record_guest_va < context_end &&
          (uint64_t)context_guest_va < nested_record_end)))
        return STRONGHOLD_WIN32_SEH_MATERIALIZE_OVERLAP;

    put_u32le(record, 0u, exception_code);
    put_u32le(record, 4u, exception_flags);
    put_u32le(record, 8u, nested_record_guest_va);
    put_u32le(record, 12u, exception_address);
    put_u32le(record, 16u, parameter_count);
    for (uint32_t i = 0u; i < parameter_count; ++i)
        put_u32le(record, 20u + (size_t)i * 4u, exception_information[i]);

    build_x86_context(cpu, context);

    /* Both ranges were validated in full before the first guest write. */
    if (!stronghold_guest_write_bytes(
            cpu->memory, exception_record_guest_va, record, sizeof(record)) ||
        !stronghold_guest_write_bytes(
            cpu->memory, context_guest_va, context, sizeof(context))) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return STRONGHOLD_WIN32_SEH_MATERIALIZE_ACCESS_VIOLATION;
    }
    return STRONGHOLD_WIN32_SEH_MATERIALIZE_OK;
}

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
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET,
            &stack_base) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET,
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
