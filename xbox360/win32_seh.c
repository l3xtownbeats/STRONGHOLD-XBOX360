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

static uint32_t align_down_16_u64(uint64_t value)
{
    return (uint32_t)(value & ~UINT64_C(0x0F));
}

StrongholdWin32SehFrameResult
stronghold_win32_seh_prepare_exception_frame(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehExceptionFrame *frame,
    uint32_t exception_code,
    uint32_t exception_flags,
    uint32_t nested_record_guest_va,
    uint32_t exception_address,
    uint32_t parameter_count,
    const uint32_t *exception_information)
{
    uint32_t stack_base = 0u;
    uint32_t stack_limit = 0u;
    uint32_t record_va = 0u;
    uint32_t context_va = 0u;
    const uint32_t original_esp = cpu != NULL ? cpu->esp : 0u;

    if (frame == NULL)
        return STRONGHOLD_WIN32_SEH_FRAME_INVALID;
    memset(frame, 0, sizeof(*frame));
    if (cpu == NULL || cpu->memory == NULL || cpu->fs_base == 0u ||
        parameter_count > STRONGHOLD_WIN32_EXCEPTION_MAXIMUM_PARAMETERS ||
        (parameter_count != 0u && exception_information == NULL))
        return STRONGHOLD_WIN32_SEH_FRAME_INVALID;

    if (!stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET, &stack_base) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET, &stack_limit) ||
        stack_base == 0u || stack_limit == 0u || stack_limit >= stack_base ||
        (stack_base & 3u) != 0u || (stack_limit & 3u) != 0u ||
        original_esp < stack_limit || original_esp > stack_base)
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_BOUNDS;

    if (original_esp < STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES)
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_OVERFLOW;
    const uint64_t record_candidate =
        (uint64_t)original_esp - STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES;
    record_va = align_down_16_u64(record_candidate);
    if ((uint64_t)record_va < STRONGHOLD_WIN32_X86_CONTEXT_BYTES)
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_OVERFLOW;
    const uint64_t context_candidate =
        (uint64_t)record_va - STRONGHOLD_WIN32_X86_CONTEXT_BYTES;
    context_va = align_down_16_u64(context_candidate);

    const uint64_t record_end =
        (uint64_t)record_va + STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES;
    const uint64_t context_end =
        (uint64_t)context_va + STRONGHOLD_WIN32_X86_CONTEXT_BYTES;
    if ((uint64_t)context_va < stack_limit ||
        record_end > stack_base || record_end > original_esp ||
        context_end > record_va ||
        !stronghold_guest_memory_contains(
            cpu->memory, context_va, STRONGHOLD_WIN32_X86_CONTEXT_BYTES) ||
        !stronghold_guest_memory_contains(
            cpu->memory, record_va, STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES))
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_OVERFLOW;

    const StrongholdWin32SehMaterializeResult materialize =
        stronghold_win32_seh_materialize_exception_state(
            cpu, record_va, context_va, exception_code, exception_flags,
            nested_record_guest_va, exception_address,
            parameter_count, exception_information);
    if (materialize != STRONGHOLD_WIN32_SEH_MATERIALIZE_OK)
        return STRONGHOLD_WIN32_SEH_FRAME_MATERIALIZE_FAILED;

    frame->original_esp = original_esp;
    frame->handler_esp = context_va;
    frame->exception_record_guest_va = record_va;
    frame->context_guest_va = context_va;
    frame->stack_base = stack_base;
    frame->stack_limit = stack_limit;
    frame->active = 1u;
    cpu->esp = context_va;
    return STRONGHOLD_WIN32_SEH_FRAME_OK;
}

StrongholdWin32SehFrameResult
stronghold_win32_seh_release_exception_frame(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehExceptionFrame *frame)
{
    uint32_t stack_base = 0u;
    uint32_t stack_limit = 0u;
    if (cpu == NULL || cpu->memory == NULL || frame == NULL ||
        frame->active != 1u || frame->original_esp == 0u ||
        frame->handler_esp == 0u)
        return STRONGHOLD_WIN32_SEH_FRAME_INVALID;

    if (cpu->esp != frame->handler_esp)
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_NOT_RESTORED;

    const uint64_t context_end =
        (uint64_t)frame->context_guest_va +
        STRONGHOLD_WIN32_X86_CONTEXT_BYTES;
    const uint64_t record_end =
        (uint64_t)frame->exception_record_guest_va +
        STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES;

    if (!stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET, &stack_base) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET, &stack_limit) ||
        stack_base != frame->stack_base ||
        stack_limit != frame->stack_limit ||
        stack_limit >= stack_base ||
        frame->original_esp < stack_limit ||
        frame->original_esp > stack_base ||
        frame->handler_esp < stack_limit ||
        frame->handler_esp >= stack_base ||
        frame->handler_esp != frame->context_guest_va ||
        (frame->context_guest_va & 0x0Fu) != 0u ||
        (frame->exception_record_guest_va & 0x0Fu) != 0u ||
        context_end > frame->exception_record_guest_va ||
        record_end > frame->original_esp ||
        !stronghold_guest_memory_contains(
            cpu->memory, frame->context_guest_va,
            STRONGHOLD_WIN32_X86_CONTEXT_BYTES) ||
        !stronghold_guest_memory_contains(
            cpu->memory, frame->exception_record_guest_va,
            STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES))
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_CHANGED;

    cpu->esp = frame->original_esp;
    frame->active = 0u;
    return STRONGHOLD_WIN32_SEH_FRAME_OK;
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


static StrongholdWin32SehUnwindPlanResult validate_exception_record_chain(
    const StrongholdGuestMemory *memory,
    uint32_t exception_record_guest_va)
{
    uint32_t visited[STRONGHOLD_WIN32_SEH_MAX_NESTED_EXCEPTION_RECORDS];
    size_t visited_count = 0u;
    uint32_t current = exception_record_guest_va;

    while (current != 0u) {
        if ((current & 3u) != 0u)
            return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_INVALID;
        for (size_t i = 0u; i < visited_count; ++i) {
            if (visited[i] == current)
                return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_CYCLE;
            const uint64_t previous_end =
                (uint64_t)visited[i] + STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES;
            const uint64_t current_end =
                (uint64_t)current + STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES;
            if ((uint64_t)current < previous_end &&
                (uint64_t)visited[i] < current_end)
                return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_OVERLAP;
        }
        if (visited_count >= STRONGHOLD_WIN32_SEH_MAX_NESTED_EXCEPTION_RECORDS)
            return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_TOO_DEEP;
        if (!stronghold_guest_memory_contains(
                memory, current, STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES))
            return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_INVALID;

        uint32_t parameter_count = 0u;
        uint32_t nested = 0u;
        if (!stronghold_guest_read32(memory, current + 8u, &nested) ||
            !stronghold_guest_read32(memory, current + 16u, &parameter_count) ||
            parameter_count > STRONGHOLD_WIN32_EXCEPTION_MAXIMUM_PARAMETERS)
            return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_INVALID;

        visited[visited_count++] = current;
        current = nested;
    }
    return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK;
}

StrongholdWin32SehUnwindPlanResult
stronghold_win32_seh_build_unwind_plan(
    StrongholdX86CpuState *cpu,
    uint32_t target_frame_guest_va,
    uint32_t target_ip_guest_va,
    uint32_t exception_record_guest_va,
    uint32_t return_value,
    StrongholdWin32SehUnwindPlan *plan)
{
    StrongholdWin32SehRegistrationRecord chain[
        STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES];
    StrongholdWin32SehUnwindPlan candidate = { 0 };
    size_t chain_count = 0u;
    size_t unwind_count = 0u;

    if (cpu == NULL || cpu->memory == NULL || plan == NULL ||
        (target_frame_guest_va != 0u && (target_frame_guest_va & 3u) != 0u))
        return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_INVALID;

    const StrongholdWin32SehWalkResult walk =
        stronghold_win32_seh_walk_registration_chain(
            cpu, chain,
            STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES,
            &chain_count);
    if (walk != STRONGHOLD_WIN32_SEH_WALK_OK)
        return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CHAIN_INVALID;

    if (target_frame_guest_va == 0u) {
        /* The Win32 contract ignores TargetIp for an exit unwind. */
        unwind_count = chain_count;
        candidate.exit_unwind = 1u;
        candidate.target_ip_guest_va = 0u;
    } else {
        size_t target_index = chain_count;
        for (size_t i = 0u; i < chain_count; ++i) {
            if (chain[i].guest_va == target_frame_guest_va) {
                target_index = i;
                break;
            }
        }
        if (target_index == chain_count)
            return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_TARGET_NOT_FOUND;
        if (target_ip_guest_va != 0u &&
            !stronghold_guest_memory_contains(cpu->memory, target_ip_guest_va, 1u))
            return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_TARGET_IP_UNMAPPED;
        /* The target frame itself is retained; only frames above it unwind. */
        unwind_count = target_index;
        candidate.target_ip_guest_va = target_ip_guest_va;
    }

    if (exception_record_guest_va != 0u) {
        const StrongholdWin32SehUnwindPlanResult record_result =
            validate_exception_record_chain(cpu->memory, exception_record_guest_va);
        if (record_result != STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK)
            return record_result;
    }

    candidate.target_frame_guest_va = target_frame_guest_va;
    candidate.exception_record_guest_va = exception_record_guest_va;
    candidate.return_value = return_value;
    candidate.frame_count = (uint32_t)unwind_count;
    for (size_t i = 0u; i < unwind_count; ++i)
        candidate.frames[i] = chain[i];

    *plan = candidate;
    return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK;
}



StrongholdWin32SehRaiseRequestResult
stronghold_win32_seh_build_raise_request_from_call_stack(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehRaiseRequest *request)
{
    static const uint32_t verified_return_sites[] = {
        UINT32_C(0x00537037),
        UINT32_C(0x0054CB60)
    };
    static const uint8_t expected_call_bytes[6] = {
        0xFFu, 0x15u, 0x1Cu, 0x21u, 0x55u, 0x00u
    };
    enum {
        RaiseExceptionArgumentBytes = 20u,
        RaiseExceptionCallBytes = 6u
    };
    uint32_t stack_base = 0u;
    uint32_t stack_limit = 0u;
    uint32_t return_va = 0u;
    uint32_t exception_code = 0u;
    uint32_t exception_flags = 0u;
    uint32_t parameter_count = 0u;
    uint32_t parameter_va = 0u;
    uint8_t call_bytes[sizeof(expected_call_bytes)];
    uint32_t parameters[STRONGHOLD_WIN32_EXCEPTION_MAXIMUM_PARAMETERS] = { 0u };
    StrongholdWin32SehRaiseRequest candidate = { 0 };
    bool verified_return_site = false;

    if (cpu == NULL || cpu->memory == NULL || request == NULL ||
        cpu->fs_base == 0u)
        return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_INVALID;

    if (!stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET, &stack_base) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET, &stack_limit) ||
        stack_limit == 0u || stack_base <= stack_limit ||
        cpu->esp < stack_limit ||
        (uint64_t)cpu->esp + RaiseExceptionArgumentBytes > stack_base ||
        !stronghold_guest_memory_contains(
            cpu->memory, cpu->esp, RaiseExceptionArgumentBytes))
        return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_STACK_UNAVAILABLE;

    if (!stronghold_guest_read32(cpu->memory, cpu->esp, &return_va) ||
        !stronghold_guest_read32(cpu->memory, cpu->esp + 4u, &exception_code) ||
        !stronghold_guest_read32(cpu->memory, cpu->esp + 8u, &exception_flags) ||
        !stronghold_guest_read32(cpu->memory, cpu->esp + 12u, &parameter_count) ||
        !stronghold_guest_read32(cpu->memory, cpu->esp + 16u, &parameter_va))
        return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_STACK_UNAVAILABLE;

    for (size_t i = 0u;
         i < sizeof(verified_return_sites) / sizeof(verified_return_sites[0]);
         ++i) {
        if (return_va == verified_return_sites[i]) {
            verified_return_site = true;
            break;
        }
    }
    if (!verified_return_site || return_va < RaiseExceptionCallBytes)
        return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_CALLSITE_UNVERIFIED;

    const uint32_t call_va = return_va - RaiseExceptionCallBytes;
    if (!stronghold_guest_read_bytes(
            cpu->memory, call_va, call_bytes, sizeof(call_bytes)) ||
        memcmp(call_bytes, expected_call_bytes, sizeof(expected_call_bytes)) != 0)
        return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_CALLSITE_UNVERIFIED;

    if (parameter_count > STRONGHOLD_WIN32_EXCEPTION_MAXIMUM_PARAMETERS)
        return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_PARAMETER_COUNT_INVALID;

    if (parameter_count != 0u) {
        const uint64_t parameter_bytes = (uint64_t)parameter_count * sizeof(uint32_t);
        if (parameter_va == 0u || (parameter_va & 3u) != 0u ||
            (uint64_t)parameter_va + parameter_bytes > UINT64_C(0x100000000) ||
            !stronghold_guest_memory_contains(
                cpu->memory, parameter_va, (size_t)parameter_bytes))
            return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_PARAMETER_ARRAY_UNMAPPED;
        for (uint32_t i = 0u; i < parameter_count; ++i) {
            if (!stronghold_guest_read32(
                    cpu->memory, parameter_va + i * sizeof(uint32_t),
                    &parameters[i]))
                return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_PARAMETER_ARRAY_UNMAPPED;
        }
    }

    const StrongholdWin32SehFrameResult frame_result =
        stronghold_win32_seh_prepare_exception_frame(
            cpu, &candidate.frame, exception_code, exception_flags, 0u,
            call_va, parameter_count, parameters);
    if (frame_result != STRONGHOLD_WIN32_SEH_FRAME_OK)
        return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_FRAME_FAILED;

    /* RaiseException captures the guest caller at the instruction after CALL.
     * cpu->eip at this point may still be the HLE import thunk, so use only the
     * return address recovered and byte-verified from the original guest stack. */
    if (!stronghold_guest_write32(
            cpu->memory,
            candidate.frame.context_guest_va +
                STRONGHOLD_WIN32_X86_CONTEXT_EIP_OFFSET,
            return_va)) {
        (void)stronghold_win32_seh_release_exception_frame(
            cpu, &candidate.frame);
        return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_FRAME_FAILED;
    }

    candidate.call_guest_va = call_va;
    candidate.return_guest_va = return_va;
    candidate.exception_code = exception_code;
    candidate.exception_flags = exception_flags;
    candidate.parameter_count = parameter_count;
    candidate.exception_information_guest_va = parameter_va;
    *request = candidate;
    return STRONGHOLD_WIN32_SEH_RAISE_REQUEST_OK;
}

StrongholdWin32SehUnwindPlanResult
stronghold_win32_seh_build_unwind_plan_from_call_stack(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehUnwindPlan *plan)
{
    static const uint32_t verified_return_sites[] = {
        UINT32_C(0x005371FA),
        UINT32_C(0x0054104B),
        UINT32_C(0x00549C60)
    };
    enum {
        RtlUnwindThunk = 0x0054E296u,
        RtlUnwindCallBytes = 5u,
        RtlUnwindThunkBytes = 6u,
        RtlUnwindArgumentBytes = 20u
    };
    static const uint8_t expected_thunk[RtlUnwindThunkBytes] = {
        0xFFu, 0x25u, 0x14u, 0x21u, 0x55u, 0x00u
    };
    uint32_t stack_base = 0u;
    uint32_t stack_limit = 0u;
    uint32_t return_va = 0u;
    uint32_t target_frame = 0u;
    uint32_t target_ip = 0u;
    uint32_t exception_record = 0u;
    uint32_t return_value = 0u;
    uint8_t call_bytes[RtlUnwindCallBytes];
    uint8_t thunk_bytes[RtlUnwindThunkBytes];
    bool verified_return_site = false;

    if (cpu == NULL || cpu->memory == NULL || plan == NULL ||
        cpu->fs_base == 0u)
        return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_INVALID;

    if (!stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET, &stack_base) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET, &stack_limit) ||
        stack_limit == 0u || stack_base <= stack_limit ||
        cpu->esp < stack_limit ||
        (uint64_t)cpu->esp + RtlUnwindArgumentBytes > stack_base ||
        !stronghold_guest_memory_contains(
            cpu->memory, cpu->esp, RtlUnwindArgumentBytes))
        return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALL_STACK_UNAVAILABLE;

    if (!stronghold_guest_read32(cpu->memory, cpu->esp, &return_va) ||
        !stronghold_guest_read32(cpu->memory, cpu->esp + 4u, &target_frame) ||
        !stronghold_guest_read32(cpu->memory, cpu->esp + 8u, &target_ip) ||
        !stronghold_guest_read32(cpu->memory, cpu->esp + 12u, &exception_record) ||
        !stronghold_guest_read32(cpu->memory, cpu->esp + 16u, &return_value))
        return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALL_STACK_UNAVAILABLE;

    for (size_t i = 0u;
         i < sizeof(verified_return_sites) / sizeof(verified_return_sites[0]);
         ++i) {
        if (return_va == verified_return_sites[i]) {
            verified_return_site = true;
            break;
        }
    }
    if (!verified_return_site || return_va < RtlUnwindCallBytes ||
        target_ip != return_va)
        return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALLSITE_UNVERIFIED;

    const uint32_t call_va = return_va - RtlUnwindCallBytes;
    if (!stronghold_guest_read_bytes(
            cpu->memory, call_va, call_bytes, sizeof(call_bytes)) ||
        call_bytes[0] != 0xE8u)
        return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALLSITE_UNVERIFIED;

    const uint32_t displacement =
        (uint32_t)call_bytes[1] |
        ((uint32_t)call_bytes[2] << 8) |
        ((uint32_t)call_bytes[3] << 16) |
        ((uint32_t)call_bytes[4] << 24);
    const uint32_t direct_target = return_va + displacement;
    if (direct_target != RtlUnwindThunk ||
        !stronghold_guest_read_bytes(
            cpu->memory, RtlUnwindThunk, thunk_bytes, sizeof(thunk_bytes)) ||
        memcmp(thunk_bytes, expected_thunk, sizeof(expected_thunk)) != 0)
        return STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALLSITE_UNVERIFIED;

    return stronghold_win32_seh_build_unwind_plan(
        cpu, target_frame, target_ip, exception_record, return_value, plan);
}
