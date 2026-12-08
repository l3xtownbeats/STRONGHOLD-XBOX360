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
    uint32_t lowest_registration_frame = 0u;
    const uint32_t original_esp = cpu != NULL ? cpu->esp : 0u;
    StrongholdWin32SehRegistrationRecord registrations[
        STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES];
    size_t registration_count = 0u;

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

    /* Determine the lowest live registration record before moving ESP. The
     * handler's temporary call frame must be below every active FS:[0] frame. */
    const StrongholdWin32SehWalkResult walk_result =
        stronghold_win32_seh_walk_registration_chain(
            cpu, registrations,
            STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES,
            &registration_count);
    if (walk_result != STRONGHOLD_WIN32_SEH_WALK_OK)
        return STRONGHOLD_WIN32_SEH_FRAME_REGISTRATION_CHAIN_INVALID;

    lowest_registration_frame = original_esp;
    for (size_t index = 0u; index < registration_count; ++index) {
        if (registrations[index].guest_va < lowest_registration_frame)
            lowest_registration_frame = registrations[index].guest_va;
    }

    if (lowest_registration_frame <
        stack_limit + STRONGHOLD_WIN32_SEH_HANDLER_STACK_RESERVE_BYTES)
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_OVERFLOW;
    const uint32_t handler_esp = align_down_16_u64(
        (uint64_t)lowest_registration_frame -
        STRONGHOLD_WIN32_SEH_HANDLER_STACK_RESERVE_BYTES);
    if (handler_esp < stack_limit || handler_esp >= lowest_registration_frame ||
        (uint64_t)handler_esp + 24u > lowest_registration_frame)
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_OVERFLOW;

    /* EXCEPTION_RECORD/CONTEXT live in a reserved non-stack guest arena. A
     * stack allocation here would overwrite the very FS:[0] records that the
     * dispatcher must inspect. The cursor is a per-CPU LIFO allocator. */
    const uint32_t scratch_base = cpu->seh_scratch_base;
    const uint32_t scratch_size = cpu->seh_scratch_size;
    const uint32_t scratch_top = cpu->seh_scratch_top;
    const uint64_t scratch_end = (uint64_t)scratch_base + scratch_size;
    if (scratch_base == 0u || scratch_size == 0u ||
        scratch_end > (uint64_t)UINT32_MAX + 1u ||
        scratch_top < scratch_base || (uint64_t)scratch_top > scratch_end ||
        (scratch_base < stack_base && scratch_end > stack_limit) ||
        !stronghold_guest_memory_contains(
            cpu->memory, scratch_base, scratch_size))
        return STRONGHOLD_WIN32_SEH_FRAME_SCRATCH_UNAVAILABLE;

    const uint64_t total_bytes =
        (uint64_t)STRONGHOLD_WIN32_X86_CONTEXT_BYTES +
        STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES +
        STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES;
    if ((uint64_t)scratch_top < (uint64_t)scratch_base + total_bytes)
        return STRONGHOLD_WIN32_SEH_FRAME_SCRATCH_UNAVAILABLE;

    const uint32_t context_va = align_down_16_u64(
        (uint64_t)scratch_top - total_bytes);
    const uint64_t context_end =
        (uint64_t)context_va + STRONGHOLD_WIN32_X86_CONTEXT_BYTES;
    const uint32_t dispatcher_context_va = (uint32_t)context_end;
    const uint64_t dispatcher_context_end =
        context_end + STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES;
    const uint32_t record_va = align_down_16_u64(dispatcher_context_end);
    const uint64_t record_end =
        (uint64_t)record_va + STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES;

    if (context_va < scratch_base ||
        (context_va & 0x0Fu) != 0u || (record_va & 0x0Fu) != 0u ||
        dispatcher_context_end > record_va || record_end > scratch_top ||
        !stronghold_guest_memory_contains(
            cpu->memory, context_va, STRONGHOLD_WIN32_X86_CONTEXT_BYTES) ||
        !stronghold_guest_memory_contains(
            cpu->memory, dispatcher_context_va,
            STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES) ||
        !stronghold_guest_memory_contains(
            cpu->memory, record_va, STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES))
        return STRONGHOLD_WIN32_SEH_FRAME_SCRATCH_UNAVAILABLE;

    const StrongholdWin32SehMaterializeResult materialize =
        stronghold_win32_seh_materialize_exception_state(
            cpu, record_va, context_va, exception_code, exception_flags,
            nested_record_guest_va, exception_address,
            parameter_count, exception_information);
    if (materialize != STRONGHOLD_WIN32_SEH_MATERIALIZE_OK)
        return STRONGHOLD_WIN32_SEH_FRAME_MATERIALIZE_FAILED;

    const uint8_t zero_dispatcher_context[
        STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES] = { 0u };
    if (!stronghold_guest_write_bytes(
            cpu->memory, dispatcher_context_va,
            zero_dispatcher_context, sizeof(zero_dispatcher_context)))
        return STRONGHOLD_WIN32_SEH_FRAME_MATERIALIZE_FAILED;

    frame->original_esp = original_esp;
    frame->handler_esp = handler_esp;
    frame->exception_record_guest_va = record_va;
    frame->context_guest_va = context_va;
    frame->dispatcher_context_guest_va = dispatcher_context_va;
    frame->stack_base = stack_base;
    frame->stack_limit = stack_limit;
    frame->scratch_previous_top = scratch_top;
    frame->scratch_top_after = context_va;
    frame->active = 1u;
    cpu->seh_scratch_top = context_va;
    cpu->esp = handler_esp;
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
        frame->handler_esp == 0u || frame->scratch_top_after == 0u)
        return STRONGHOLD_WIN32_SEH_FRAME_INVALID;

    if (cpu->esp != frame->handler_esp)
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_NOT_RESTORED;

    const uint64_t scratch_end =
        (uint64_t)cpu->seh_scratch_base + cpu->seh_scratch_size;
    const uint64_t context_end =
        (uint64_t)frame->context_guest_va +
        STRONGHOLD_WIN32_X86_CONTEXT_BYTES;
    const uint64_t dispatcher_context_end =
        (uint64_t)frame->dispatcher_context_guest_va +
        STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES;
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
        frame->handler_esp >= frame->original_esp ||
        (frame->context_guest_va & 0x0Fu) != 0u ||
        (frame->exception_record_guest_va & 0x0Fu) != 0u ||
        frame->scratch_top_after != frame->context_guest_va ||
        cpu->seh_scratch_top != frame->scratch_top_after ||
        frame->scratch_previous_top < frame->scratch_top_after ||
        (uint64_t)frame->scratch_previous_top > scratch_end ||
        frame->context_guest_va < cpu->seh_scratch_base ||
        record_end > frame->scratch_previous_top ||
        context_end != frame->dispatcher_context_guest_va ||
        dispatcher_context_end > frame->exception_record_guest_va ||
        !stronghold_guest_memory_contains(
            cpu->memory, frame->context_guest_va,
            STRONGHOLD_WIN32_X86_CONTEXT_BYTES) ||
        !stronghold_guest_memory_contains(
            cpu->memory, frame->dispatcher_context_guest_va,
            STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES) ||
        !stronghold_guest_memory_contains(
            cpu->memory, frame->exception_record_guest_va,
            STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES))
        return STRONGHOLD_WIN32_SEH_FRAME_STACK_CHANGED;

    cpu->esp = frame->original_esp;
    cpu->seh_scratch_top = frame->scratch_previous_top;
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
        (target_frame != 0u && target_ip != return_va))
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



static bool seh_guest_array_contains(
    const StrongholdGuestMemory *memory,
    uint32_t guest_va,
    uint32_t count,
    uint32_t stride)
{
    const uint64_t bytes = (uint64_t)count * stride;
    if (memory == NULL || guest_va == 0u ||
        (guest_va & 3u) != 0u || bytes == 0u ||
        bytes > SIZE_MAX || bytes > UINT32_MAX)
        return false;
    return stronghold_guest_memory_contains(
        memory, guest_va, (size_t)bytes);
}

static bool seh_read_func_info_word(
    const StrongholdGuestMemory *memory,
    uint32_t base,
    uint32_t offset,
    uint32_t *value)
{
    const uint64_t address = (uint64_t)base + offset;
    if (address > UINT32_MAX)
        return false;
    return stronghold_guest_read32(memory, (uint32_t)address, value);
}

StrongholdWin32SehFuncInfoResult
stronghold_win32_seh_validate_func_info(
    const StrongholdX86CpuState *cpu,
    uint32_t func_info_guest_va,
    StrongholdWin32SehFuncInfoSummary *summary)
{
    enum {
        FuncInfoMagicOffset = 0x00u,
        FuncInfoMaxStateOffset = 0x04u,
        FuncInfoUnwindMapOffset = 0x08u,
        FuncInfoTryBlockCountOffset = 0x0Cu,
        FuncInfoTryBlockMapOffset = 0x10u,
        FuncInfoIpMapCountOffset = 0x14u,
        FuncInfoIpMapOffset = 0x18u,
        FuncInfoESTypeListOffset = 0x1Cu,
        FuncInfoEHFlagsOffset = 0x20u,

        UnwindMapToStateOffset = 0x00u,
        UnwindMapActionOffset = 0x04u,

        TryBlockTryLowOffset = 0x00u,
        TryBlockTryHighOffset = 0x04u,
        TryBlockCatchHighOffset = 0x08u,
        TryBlockCatchCountOffset = 0x0Cu,
        TryBlockHandlersOffset = 0x10u,

        HandlerTypeDescriptorOffset = 0x04u,
        HandlerTypeHandlerOffset = 0x0Cu,
        EstypeListCountOffset = 0x00u,
        EstypeListArrayOffset = 0x04u,
        TypeDescriptorMinimumBytes = 9u
    };
    uint32_t magic = 0u;
    uint32_t max_state_raw = 0u;
    uint32_t unwind_map_va = 0u;
    uint32_t try_block_count = 0u;
    uint32_t try_block_map_va = 0u;
    uint32_t ip_map_count = 0u;
    uint32_t ip_map_va = 0u;
    uint32_t estype_list_va = 0u;
    uint32_t eh_flags = 0u;
    uint32_t estype_count = 0u;
    uint32_t total_catches = 0u;
    StrongholdWin32SehFuncInfoSummary candidate = { 0 };

    if (cpu == NULL || cpu->memory == NULL || summary == NULL ||
        func_info_guest_va == 0u || (func_info_guest_va & 3u) != 0u)
        return STRONGHOLD_WIN32_SEH_FUNC_INFO_INVALID;

    /* VC8 EH3 FuncInfo is nine DWORDs (36 bytes) on this x86 target:
     * magic, maxState, pUnwindMap, nTryBlocks, pTryBlockMap,
     * nIPMapEntries, pIPtoStateMap, pESTypeList, EHFlags. */
    if (!stronghold_guest_memory_contains(
            cpu->memory, func_info_guest_va,
            STRONGHOLD_WIN32_MSVC_EH_FUNC_INFO_BYTES))
        return STRONGHOLD_WIN32_SEH_FUNC_INFO_ACCESS_VIOLATION;

    if (!seh_read_func_info_word(
            cpu->memory, func_info_guest_va, FuncInfoMagicOffset, &magic) ||
        !seh_read_func_info_word(
            cpu->memory, func_info_guest_va, FuncInfoMaxStateOffset,
            &max_state_raw) ||
        !seh_read_func_info_word(
            cpu->memory, func_info_guest_va, FuncInfoUnwindMapOffset,
            &unwind_map_va) ||
        !seh_read_func_info_word(
            cpu->memory, func_info_guest_va, FuncInfoTryBlockCountOffset,
            &try_block_count) ||
        !seh_read_func_info_word(
            cpu->memory, func_info_guest_va, FuncInfoTryBlockMapOffset,
            &try_block_map_va) ||
        !seh_read_func_info_word(
            cpu->memory, func_info_guest_va, FuncInfoIpMapCountOffset,
            &ip_map_count) ||
        !seh_read_func_info_word(
            cpu->memory, func_info_guest_va, FuncInfoIpMapOffset,
            &ip_map_va) ||
        !seh_read_func_info_word(
            cpu->memory, func_info_guest_va, FuncInfoESTypeListOffset,
            &estype_list_va) ||
        !seh_read_func_info_word(
            cpu->memory, func_info_guest_va, FuncInfoEHFlagsOffset,
            &eh_flags))
        return STRONGHOLD_WIN32_SEH_FUNC_INFO_ACCESS_VIOLATION;

    /* This locked executable uses the MSVC 8 EH3/VC8 FuncInfo magic only. */
    if (magic != UINT32_C(0x19930522))
        return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_MAGIC;

    /* Microsoft EH3 reserves IP-to-state metadata on x86. */
    if (ip_map_count != 0u || ip_map_va != 0u)
        return STRONGHOLD_WIN32_SEH_FUNC_INFO_UNSUPPORTED_X86_LAYOUT;

    /* VC8 defines FI_EHS_FLAG and FI_DYNSTKALIGN_FLAG in EHFlags. */
    if ((eh_flags & ~STRONGHOLD_WIN32_MSVC_EH_FLAGS_ALLOWED) != 0u)
        return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_FLAGS;

    const int32_t max_state = (int32_t)max_state_raw;
    if (max_state < -1 ||
        max_state > (int32_t)STRONGHOLD_WIN32_MSVC_EH_MAX_STATES ||
        try_block_count > STRONGHOLD_WIN32_MSVC_EH_MAX_TRY_BLOCKS)
        return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_COUNT;

    /* maxState is the number of UnwindMap entries, not the last index. */
    const uint32_t unwind_count = max_state < 0
        ? 0u
        : (uint32_t)max_state;
    if ((unwind_count == 0u && unwind_map_va != 0u) ||
        (unwind_count != 0u &&
         !seh_guest_array_contains(
             cpu->memory, unwind_map_va, unwind_count,
             STRONGHOLD_WIN32_MSVC_EH_UNWIND_MAP_ENTRY_BYTES)))
        return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;

    for (uint32_t i = 0u; i < unwind_count; ++i) {
        const uint64_t entry_va64 =
            (uint64_t)unwind_map_va +
            (uint64_t)i * STRONGHOLD_WIN32_MSVC_EH_UNWIND_MAP_ENTRY_BYTES;
        if (entry_va64 > UINT32_MAX)
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;
        const uint32_t entry_va = (uint32_t)entry_va64;
        uint32_t to_state_raw = 0u;
        uint32_t action_va = 0u;
        if (!seh_read_func_info_word(
                cpu->memory, entry_va, UnwindMapToStateOffset,
                &to_state_raw) ||
            !seh_read_func_info_word(
                cpu->memory, entry_va, UnwindMapActionOffset,
                &action_va))
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_ACCESS_VIOLATION;
        const int32_t to_state = (int32_t)to_state_raw;
        if (to_state < -1 || to_state > max_state)
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_STATE;
        if (action_va != 0u &&
            !stronghold_guest_memory_contains(cpu->memory, action_va, 1u))
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;
    }

    if ((try_block_count == 0u && try_block_map_va != 0u) ||
        (try_block_count != 0u &&
         !seh_guest_array_contains(
             cpu->memory, try_block_map_va, try_block_count,
             STRONGHOLD_WIN32_MSVC_EH_TRY_BLOCK_ENTRY_BYTES)))
        return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;

    for (uint32_t i = 0u; i < try_block_count; ++i) {
        const uint64_t entry_va64 =
            (uint64_t)try_block_map_va +
            (uint64_t)i * STRONGHOLD_WIN32_MSVC_EH_TRY_BLOCK_ENTRY_BYTES;
        if (entry_va64 > UINT32_MAX)
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;
        const uint32_t entry_va = (uint32_t)entry_va64;
        uint32_t try_low_raw = 0u;
        uint32_t try_high_raw = 0u;
        uint32_t catch_high_raw = 0u;
        uint32_t catch_count = 0u;
        uint32_t handlers_va = 0u;
        if (!seh_read_func_info_word(
                cpu->memory, entry_va, TryBlockTryLowOffset, &try_low_raw) ||
            !seh_read_func_info_word(
                cpu->memory, entry_va, TryBlockTryHighOffset, &try_high_raw) ||
            !seh_read_func_info_word(
                cpu->memory, entry_va, TryBlockCatchHighOffset, &catch_high_raw) ||
            !seh_read_func_info_word(
                cpu->memory, entry_va, TryBlockCatchCountOffset, &catch_count) ||
            !seh_read_func_info_word(
                cpu->memory, entry_va, TryBlockHandlersOffset, &handlers_va))
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_ACCESS_VIOLATION;

        const int32_t try_low = (int32_t)try_low_raw;
        const int32_t try_high = (int32_t)try_high_raw;
        const int32_t catch_high = (int32_t)catch_high_raw;
        if (try_low < 0 || try_high < try_low || try_high > max_state ||
            catch_high < try_high || catch_high > max_state ||
            catch_count == 0u ||
            catch_count > STRONGHOLD_WIN32_MSVC_EH_MAX_CATCHES)
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_STATE;

        if (!seh_guest_array_contains(
                cpu->memory, handlers_va, catch_count,
                STRONGHOLD_WIN32_MSVC_EH_HANDLER_TYPE_BYTES))
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;

        for (uint32_t j = 0u; j < catch_count; ++j) {
            const uint64_t handler_va64 =
                (uint64_t)handlers_va +
                (uint64_t)j * STRONGHOLD_WIN32_MSVC_EH_HANDLER_TYPE_BYTES;
            if (handler_va64 > UINT32_MAX)
                return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;
            const uint32_t handler_va = (uint32_t)handler_va64;
            uint32_t type_descriptor_va = 0u;
            uint32_t handler_code_va = 0u;
            if (!seh_read_func_info_word(
                    cpu->memory, handler_va, HandlerTypeDescriptorOffset,
                    &type_descriptor_va) ||
                !seh_read_func_info_word(
                    cpu->memory, handler_va, HandlerTypeHandlerOffset,
                    &handler_code_va))
                return STRONGHOLD_WIN32_SEH_FUNC_INFO_ACCESS_VIOLATION;
            if ((type_descriptor_va != 0u &&
                 !stronghold_guest_memory_contains(
                     cpu->memory, type_descriptor_va,
                     TypeDescriptorMinimumBytes)) ||
                handler_code_va == 0u ||
                !stronghold_guest_memory_contains(
                    cpu->memory, handler_code_va, 1u))
                return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_HANDLER;
        }
        total_catches += catch_count;
    }

    /* pESTypeList is an optional { signed count, HandlerType* } pair. */
    if (estype_list_va != 0u) {
        uint32_t estype_count_raw = 0u;
        uint32_t estype_array_va = 0u;
        if (!stronghold_guest_memory_contains(
                cpu->memory, estype_list_va,
                STRONGHOLD_WIN32_MSVC_EH_ESTYPE_LIST_BYTES) ||
            !seh_read_func_info_word(
                cpu->memory, estype_list_va, EstypeListCountOffset,
                &estype_count_raw) ||
            !seh_read_func_info_word(
                cpu->memory, estype_list_va, EstypeListArrayOffset,
                &estype_array_va))
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;

        const int32_t signed_count = (int32_t)estype_count_raw;
        if (signed_count < 0 ||
            signed_count > (int32_t)STRONGHOLD_WIN32_MSVC_EH_MAX_CATCHES)
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_COUNT;
        estype_count = (uint32_t)signed_count;

        if ((estype_count == 0u && estype_array_va != 0u) ||
            (estype_count != 0u &&
             !seh_guest_array_contains(
                 cpu->memory, estype_array_va, estype_count,
                 STRONGHOLD_WIN32_MSVC_EH_HANDLER_TYPE_BYTES)))
            return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;

        for (uint32_t i = 0u; i < estype_count; ++i) {
            const uint64_t type_entry_va64 =
                (uint64_t)estype_array_va +
                (uint64_t)i * STRONGHOLD_WIN32_MSVC_EH_HANDLER_TYPE_BYTES;
            if (type_entry_va64 > UINT32_MAX)
                return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER;
            uint32_t type_descriptor_va = 0u;
            if (!seh_read_func_info_word(
                    cpu->memory, (uint32_t)type_entry_va64,
                    HandlerTypeDescriptorOffset, &type_descriptor_va) ||
                type_descriptor_va == 0u ||
                !stronghold_guest_memory_contains(
                    cpu->memory, type_descriptor_va,
                    TypeDescriptorMinimumBytes))
                return STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_HANDLER;
        }
    }

    candidate.guest_va = func_info_guest_va;
    candidate.magic = magic;
    candidate.max_state = max_state;
    candidate.unwind_map_guest_va = unwind_map_va;
    candidate.unwind_map_count = unwind_count;
    candidate.try_block_map_guest_va = try_block_map_va;
    candidate.try_block_count = try_block_count;
    candidate.ip_to_state_map_guest_va = 0u;
    candidate.ip_to_state_count = 0u;
    candidate.estype_list_guest_va = estype_list_va;
    candidate.estype_list_count = estype_count;
    candidate.eh_flags = eh_flags;
    candidate.total_catch_handlers = total_catches;
    *summary = candidate;
    return STRONGHOLD_WIN32_SEH_FUNC_INFO_OK;
}
