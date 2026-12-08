#include "win32_seh.h"
#include "recomp_call.h"
#include "recomp_dispatch.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "guest_memory.h"

static void test_exception_state_materialization(void)
{
    uint8_t arena[0x4000] = { 0u };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    const uint32_t information[3] = {
        0x19930520u, 0x11111111u, 0x22222222u
    };
    const uint32_t record_va = 0x00401000u;
    const uint32_t context_va = 0x00401100u;
    uint32_t value = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eax = 0xA0A0A0A0u;
    cpu.ecx = 0xC1C1C1C1u;
    cpu.edx = 0xD2D2D2D2u;
    cpu.ebx = 0xB3B3B3B3u;
    cpu.esp = 0x00403F00u;
    cpu.ebp = 0xB4B4B4B4u;
    cpu.esi = 0x51515151u;
    cpu.edi = 0xD1D1D1D1u;
    cpu.eip = 0x00537037u;
    cpu.segment[0] = 0x001Bu;
    cpu.segment[1] = 0x0023u;
    cpu.segment[2] = 0x002Bu;
    cpu.segment[3] = 0x0033u;
    cpu.segment[4] = 0x0043u;
    cpu.segment[5] = 0x0023u;
    stronghold_x86_eflags_unpack(&cpu, 0x00000297u);

    assert(stronghold_win32_seh_materialize_exception_state(
        &cpu, record_va, context_va, 0xE06D7363u, 1u, 0u,
        0x00537031u, 3u, information) ==
        STRONGHOLD_WIN32_SEH_MATERIALIZE_OK);

    /* EXCEPTION_RECORD is 0x50 bytes; unused information slots are zero. */
    assert(stronghold_guest_read32(&memory, record_va + 0x00u, &value));
    assert(value == 0xE06D7363u);
    assert(stronghold_guest_read32(&memory, record_va + 0x04u, &value));
    assert(value == 1u);
    assert(stronghold_guest_read32(&memory, record_va + 0x08u, &value));
    assert(value == 0u);
    assert(stronghold_guest_read32(&memory, record_va + 0x0Cu, &value));
    assert(value == 0x00537031u);
    assert(stronghold_guest_read32(&memory, record_va + 0x10u, &value));
    assert(value == 3u);
    for (uint32_t i = 0u; i < 3u; ++i) {
        assert(stronghold_guest_read32(
            &memory, record_va + 0x14u + i * 4u, &value));
        assert(value == information[i]);
    }
    assert(stronghold_guest_read32(&memory, record_va + 0x14u + 3u * 4u, &value));
    assert(value == 0u);

    /* x86 CONTEXT: advertise only fields fully represented by this CPU. */
    assert(stronghold_guest_read32(
        &memory, context_va + STRONGHOLD_WIN32_X86_CONTEXT_FLAGS_OFFSET, &value));
    assert(value == STRONGHOLD_WIN32_X86_CONTEXT_GUEST_FLAGS);
    assert(stronghold_guest_read32(
        &memory, context_va + STRONGHOLD_WIN32_X86_CONTEXT_EAX_OFFSET, &value));
    assert(value == cpu.eax);
    assert(stronghold_guest_read32(
        &memory, context_va + STRONGHOLD_WIN32_X86_CONTEXT_ECX_OFFSET, &value));
    assert(value == cpu.ecx);
    assert(stronghold_guest_read32(
        &memory, context_va + STRONGHOLD_WIN32_X86_CONTEXT_EIP_OFFSET, &value));
    assert(value == cpu.eip);
    assert(stronghold_guest_read32(
        &memory, context_va + STRONGHOLD_WIN32_X86_CONTEXT_ESP_OFFSET, &value));
    assert(value == cpu.esp);
    assert(stronghold_guest_read32(
        &memory, context_va + STRONGHOLD_WIN32_X86_CONTEXT_SEG_FS_OFFSET, &value));
    assert(value == 0x33u);
    assert(stronghold_guest_read32(
        &memory, context_va + STRONGHOLD_WIN32_X86_CONTEXT_EFLAGS_OFFSET, &value));
    assert(value == stronghold_x86_eflags_pack(&cpu));
    assert(stronghold_guest_read32(&memory, context_va + 0x04u, &value));
    assert(value == 0u); /* Debug registers are not advertised. */
    assert(stronghold_guest_read32(&memory, context_va + 0x1Cu, &value));
    assert(value == 0u); /* FLOATING_SAVE_AREA not advertised. */

    /* Fail closed on invalid parameter count, misalignment, overlap and bounds. */
    assert(stronghold_win32_seh_materialize_exception_state(
        &cpu, record_va, context_va, 1u, 0u, 0u, cpu.eip, 16u, information) ==
        STRONGHOLD_WIN32_SEH_MATERIALIZE_INVALID);
    assert(stronghold_win32_seh_materialize_exception_state(
        &cpu, record_va + 1u, context_va, 1u, 0u, 0u, cpu.eip, 0u, NULL) ==
        STRONGHOLD_WIN32_SEH_MATERIALIZE_INVALID);
    assert(stronghold_win32_seh_materialize_exception_state(
        &cpu, record_va, record_va + 4u, 1u, 0u, 0u, cpu.eip, 0u, NULL) ==
        STRONGHOLD_WIN32_SEH_MATERIALIZE_OVERLAP);
    assert(stronghold_win32_seh_materialize_exception_state(
        &cpu, record_va, context_va, 1u, 0u, record_va + 1u,
        cpu.eip, 0u, NULL) ==
        STRONGHOLD_WIN32_SEH_MATERIALIZE_INVALID);
    assert(stronghold_win32_seh_materialize_exception_state(
        &cpu, record_va, context_va, 1u, 0u, record_va,
        cpu.eip, 0u, NULL) ==
        STRONGHOLD_WIN32_SEH_MATERIALIZE_OVERLAP);
    assert(stronghold_win32_seh_materialize_exception_state(
        &cpu, record_va, context_va, 1u, 0u, context_va + 4u,
        cpu.eip, 0u, NULL) ==
        STRONGHOLD_WIN32_SEH_MATERIALIZE_OVERLAP);
    assert(stronghold_win32_seh_materialize_exception_state(
        &cpu, record_va, context_va, 1u, 0u, 0x00403FC0u,
        cpu.eip, 0u, NULL) ==
        STRONGHOLD_WIN32_SEH_MATERIALIZE_ACCESS_VIOLATION);
    assert(stronghold_win32_seh_materialize_exception_state(
        &cpu, 0x00403FC0u, 0x00401100u, 1u, 0u, 0u, cpu.eip, 0u, NULL) ==
        STRONGHOLD_WIN32_SEH_MATERIALIZE_ACCESS_VIOLATION);
}

static void test_exception_frame_stack_lifecycle(void)
{
    uint8_t arena[0x10000] = { 0u };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdWin32SehExceptionFrame frame = { 0 };
    const uint32_t original_esp = 0x00407FF0u;
    const uint32_t record_information[2] = { 0xAAu, 0xBBu };
    uint32_t saved_esp = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.fs_base = 0x00401000u;
    cpu.esp = original_esp;
    cpu.seh_scratch_base = 0x00408000u;
    cpu.seh_scratch_size = 0x1000u;
    cpu.seh_scratch_top = 0x00409000u;
    assert(stronghold_guest_write32(
        &memory, cpu.fs_base + STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET,
        0x00408000u));
    assert(stronghold_guest_write32(
        &memory, cpu.fs_base + STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET,
        0x00402000u));
    const uint32_t live_registration = original_esp - 0x20u;
    assert(stronghold_guest_write32(
        &memory, cpu.fs_base, live_registration));
    assert(stronghold_guest_write32(
        &memory, live_registration, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    assert(stronghold_guest_write32(
        &memory, live_registration + 4u, 0x00400500u));

    assert(stronghold_win32_seh_prepare_exception_frame(
        &cpu, &frame, 0xE06D7363u, 1u, 0u, 0x00537031u,
        2u, record_information) == STRONGHOLD_WIN32_SEH_FRAME_OK);
    assert(frame.active == 1u);
    assert(frame.original_esp == original_esp);
    assert(frame.handler_esp == cpu.esp);
    assert(frame.handler_esp < live_registration);
    assert(frame.handler_esp + 24u <= live_registration);
    assert(frame.context_guest_va != cpu.esp);
    assert(frame.context_guest_va >= cpu.seh_scratch_base);
    assert(frame.dispatcher_context_guest_va ==
        frame.context_guest_va + STRONGHOLD_WIN32_X86_CONTEXT_BYTES);
    assert(frame.dispatcher_context_guest_va +
        STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES <=
        frame.exception_record_guest_va);
    assert(frame.exception_record_guest_va >=
        frame.dispatcher_context_guest_va +
        STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES);
    assert(frame.exception_record_guest_va +
        STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES <=
        frame.scratch_previous_top);
    assert(frame.scratch_top_after == frame.context_guest_va);
    assert(cpu.seh_scratch_top == frame.scratch_top_after);
    uint32_t live_next = 0u;
    uint32_t live_handler = 0u;
    assert(stronghold_guest_read32(&memory, live_registration, &live_next));
    assert(stronghold_guest_read32(
        &memory, live_registration + 4u, &live_handler));
    assert(live_next == STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END);
    assert(live_handler == 0x00400500u);
    uint32_t dispatcher_context_first = UINT32_MAX;
    assert(stronghold_guest_read32(
        &memory, frame.dispatcher_context_guest_va,
        &dispatcher_context_first));
    assert(dispatcher_context_first == 0u);
    assert((frame.context_guest_va & 0x0Fu) == 0u);
    assert((frame.exception_record_guest_va & 0x0Fu) == 0u);
    assert(stronghold_guest_read32(
        &memory,
        frame.context_guest_va + STRONGHOLD_WIN32_X86_CONTEXT_ESP_OFFSET,
        &saved_esp));
    assert(saved_esp == original_esp);
    assert(stronghold_guest_read32(
        &memory, frame.exception_record_guest_va, &saved_esp));
    assert(saved_esp == 0xE06D7363u);

    /* Handler calls may grow below the reserved frame, but release is only
     * allowed when the handler stack returns to the reservation boundary. */
    cpu.esp = frame.handler_esp - 16u;
    assert(stronghold_win32_seh_release_exception_frame(
        &cpu, &frame) == STRONGHOLD_WIN32_SEH_FRAME_STACK_NOT_RESTORED);
    cpu.esp = frame.handler_esp;
    assert(stronghold_guest_write32(
        &memory, cpu.fs_base + STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET,
        0x00409000u));
    assert(stronghold_win32_seh_release_exception_frame(
        &cpu, &frame) == STRONGHOLD_WIN32_SEH_FRAME_STACK_CHANGED);
    assert(frame.active == 1u);
    assert(stronghold_guest_write32(
        &memory, cpu.fs_base + STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET,
        0x00408000u));
    assert(stronghold_win32_seh_release_exception_frame(
        &cpu, &frame) == STRONGHOLD_WIN32_SEH_FRAME_OK);
    assert(cpu.esp == original_esp);
    assert(frame.active == 0u);
    assert(cpu.seh_scratch_top == 0x00409000u);

    /* Nested exception frames allocate LIFO in scratch and keep the live
     * registration record untouched while each handler stack moves downward. */
    StrongholdWin32SehExceptionFrame outer_frame = { 0 };
    StrongholdWin32SehExceptionFrame inner_frame = { 0 };
    assert(stronghold_win32_seh_prepare_exception_frame(
        &cpu, &outer_frame, 0xE06D7363u, 0u, 0u, 0x00537031u,
        0u, NULL) == STRONGHOLD_WIN32_SEH_FRAME_OK);
    const uint32_t outer_handler_esp = outer_frame.handler_esp;
    const uint32_t outer_scratch_top = cpu.seh_scratch_top;
    assert(stronghold_win32_seh_prepare_exception_frame(
        &cpu, &inner_frame, 0xC0000005u, 0u, 0u, 0x00537031u,
        0u, NULL) == STRONGHOLD_WIN32_SEH_FRAME_OK);
    assert(inner_frame.handler_esp < outer_handler_esp);
    assert(cpu.seh_scratch_top == inner_frame.scratch_top_after);
    assert(stronghold_win32_seh_release_exception_frame(
        &cpu, &inner_frame) == STRONGHOLD_WIN32_SEH_FRAME_OK);
    assert(cpu.esp == outer_handler_esp);
    assert(cpu.seh_scratch_top == outer_scratch_top);
    assert(stronghold_win32_seh_release_exception_frame(
        &cpu, &outer_frame) == STRONGHOLD_WIN32_SEH_FRAME_OK);
    assert(cpu.esp == original_esp);
    assert(cpu.seh_scratch_top == 0x00409000u);

    /* Insufficient free stack is rejected without changing ESP or the output. */
    memset(&frame, 0, sizeof(frame));
    cpu.esp = 0x00402100u;
    assert(stronghold_win32_seh_prepare_exception_frame(
        &cpu, &frame, 0xC0000005u, 0u, 0u, cpu.eip, 0u, NULL) ==
        STRONGHOLD_WIN32_SEH_FRAME_STACK_OVERFLOW);
    assert(cpu.esp == 0x00402100u);
    assert(frame.active == 0u);

    /* The allocator fails closed when the caller's ESP is outside NT_TIB. */
    cpu.esp = 0x00401FF0u;
    assert(stronghold_win32_seh_prepare_exception_frame(
        &cpu, &frame, 0xC0000005u, 0u, 0u, cpu.eip, 0u, NULL) ==
        STRONGHOLD_WIN32_SEH_FRAME_STACK_BOUNDS);
    assert(cpu.esp == 0x00401FF0u);
}

static void put_record(
    StrongholdGuestMemory *memory,
    uint32_t frame_va,
    uint32_t next_va,
    uint32_t handler_va)
{
    assert(stronghold_guest_write32(memory, frame_va, next_va));
    assert(stronghold_guest_write32(
        memory, frame_va + 4u, handler_va));
}

static void put_exception_record(
    StrongholdGuestMemory *memory,
    uint32_t record_va,
    uint32_t nested_va,
    uint32_t parameter_count)
{
    assert(stronghold_guest_write32(memory, record_va + 0u, 0xE06D7363u));
    assert(stronghold_guest_write32(memory, record_va + 4u, 0u));
    assert(stronghold_guest_write32(memory, record_va + 8u, nested_va));
    assert(stronghold_guest_write32(memory, record_va + 12u, 0x00400500u));
    assert(stronghold_guest_write32(memory, record_va + 16u, parameter_count));
}

static void test_rtl_unwind_call_stack_decoder(void)
{
    const uint32_t return_sites[3] = {
        0x005371FAu, 0x0054104Bu, 0x00549C60u
    };
    const uint32_t target_frame = 0x02001100u;
    const uint32_t tib_va = 0x00401000u;
    const uint32_t stack_base = 0x02010000u;
    const uint32_t stack_limit = 0x02000000u;
    const uint32_t stack_pointer = 0x0200F000u;
    const uint32_t thunk_va = 0x0054E296u;
    uint8_t *const arena = (uint8_t *)calloc(0x02000000u, 1u);
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdWin32SehUnwindPlan plan;

    assert(arena != NULL);
    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, 0x02000000u));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.fs_base = tib_va;
    cpu.esp = stack_pointer;
    cpu.eip = 0xF0000000u;
    assert(stronghold_guest_write32(
        &memory, tib_va + STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET,
        stack_base));
    assert(stronghold_guest_write32(
        &memory, tib_va + STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET,
        stack_limit));
    put_record(&memory, 0x02001000u, target_frame, 0x00400500u);
    put_record(
        &memory, target_frame, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END,
        0x00400600u);
    assert(stronghold_x86_fs_write32(&cpu, 0u, 0x02001000u));
    static const uint8_t rtl_unwind_thunk[6] = {
        0xFFu, 0x25u, 0x14u, 0x21u, 0x55u, 0x00u
    };
    assert(stronghold_guest_write_bytes(
        &memory, 0x0054E296u, rtl_unwind_thunk, sizeof(rtl_unwind_thunk)));

    for (size_t i = 0u; i < 3u; ++i) {
        const uint32_t return_va = return_sites[i];
        const uint32_t call_va = return_va - 5u;
        const uint32_t displacement = thunk_va - return_va;
        const uint8_t call[5] = {
            0xE8u,
            (uint8_t)displacement,
            (uint8_t)(displacement >> 8),
            (uint8_t)(displacement >> 16),
            (uint8_t)(displacement >> 24)
        };
        assert(stronghold_guest_write_bytes(
            &memory, call_va, call, sizeof(call)));
        assert(stronghold_guest_write32(&memory, stack_pointer, return_va));
        assert(stronghold_guest_write32(
            &memory, stack_pointer + 4u, target_frame));
        assert(stronghold_guest_write32(
            &memory, stack_pointer + 8u, return_va));
        assert(stronghold_guest_write32(
            &memory, stack_pointer + 12u, 0u));
        assert(stronghold_guest_write32(
            &memory, stack_pointer + 16u, (uint32_t)(0x100u + i)));

        assert(stronghold_win32_seh_build_unwind_plan_from_call_stack(
            &cpu, &plan) == STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK);
        assert(plan.target_frame_guest_va == target_frame);
        assert(plan.target_ip_guest_va == return_va);
        assert(plan.exception_record_guest_va == 0u);
        assert(plan.return_value == (uint32_t)(0x100u + i));
        assert(plan.frame_count == 1u);
        assert(plan.frames[0].guest_va == 0x02001000u);
        assert(cpu.esp == stack_pointer);
        assert(cpu.eip == 0xF0000000u);
    }

    /* A forged or corrupted thunk target must fail before publishing a plan. */
    {
        const uint32_t return_va = return_sites[0];
        const uint32_t call_va = return_va - 5u;
        const uint8_t bad_call[5] = { 0xE8u, 0u, 0u, 0u, 0u };
        StrongholdWin32SehUnwindPlan before;
        memset(&plan, 0xA5, sizeof(plan));
        before = plan;
        assert(stronghold_guest_write_bytes(
            &memory, call_va, bad_call, sizeof(bad_call)));
        assert(stronghold_guest_write32(&memory, stack_pointer, return_va));
        assert(stronghold_win32_seh_build_unwind_plan_from_call_stack(
            &cpu, &plan) ==
            STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALLSITE_UNVERIFIED);
        assert(memcmp(&plan, &before, sizeof(plan)) == 0);

        const uint32_t displacement = 0x0054E296u - return_va;
        const uint8_t call[5] = {
            0xE8u, (uint8_t)displacement, (uint8_t)(displacement >> 8),
            (uint8_t)(displacement >> 16), (uint8_t)(displacement >> 24)
        };
        assert(stronghold_guest_write_bytes(&memory, call_va, call, sizeof(call)));
        assert(stronghold_guest_write32(&memory, stack_pointer, return_va));
        assert(stronghold_guest_write32(&memory, stack_pointer + 4u, target_frame));
        assert(stronghold_guest_write32(&memory, stack_pointer + 8u, 0x00401234u));
        assert(stronghold_guest_write32(&memory, stack_pointer + 12u, 0u));
        assert(stronghold_guest_write32(&memory, stack_pointer + 16u, 0u));
        assert(stronghold_win32_seh_build_unwind_plan_from_call_stack(
            &cpu, &plan) ==
            STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALLSITE_UNVERIFIED);
        assert(stronghold_guest_write_bytes(
            &memory, call_va, call, sizeof(call)));
        assert(stronghold_guest_write32(&memory, stack_pointer, return_va));
        assert(stronghold_guest_write32(
            &memory, stack_pointer + 8u, return_va));
        const uint8_t wrong_thunk[6] = {
            0xFFu, 0x25u, 0x1Cu, 0x21u, 0x55u, 0x00u
        };
        assert(stronghold_guest_write_bytes(
            &memory, 0x0054E296u, wrong_thunk, sizeof(wrong_thunk)));
        assert(stronghold_win32_seh_build_unwind_plan_from_call_stack(
            &cpu, &plan) ==
            STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALLSITE_UNVERIFIED);
    }

    /* Win32 exit-unwind ignores TargetIp when TargetFrame is NULL. */
    {
        assert(stronghold_guest_write_bytes(
            &memory, thunk_va, rtl_unwind_thunk, sizeof(rtl_unwind_thunk)));
        const uint32_t return_va = return_sites[0];
        const uint32_t call_va = return_va - 5u;
        const uint32_t displacement = thunk_va - return_va;
        const uint8_t call[5] = {
            0xE8u, (uint8_t)displacement, (uint8_t)(displacement >> 8),
            (uint8_t)(displacement >> 16), (uint8_t)(displacement >> 24)
        };
        assert(stronghold_guest_write_bytes(&memory, call_va, call, sizeof(call)));
        assert(stronghold_guest_write32(&memory, stack_pointer, return_va));
        assert(stronghold_guest_write32(&memory, stack_pointer + 4u, 0u));
        assert(stronghold_guest_write32(&memory, stack_pointer + 8u, 0u));
        assert(stronghold_guest_write32(&memory, stack_pointer + 12u, 0u));
        assert(stronghold_guest_write32(&memory, stack_pointer + 16u, 0x55AAu));
        cpu.esp = stack_pointer;
        const StrongholdWin32SehUnwindPlanResult exit_result =
            stronghold_win32_seh_build_unwind_plan_from_call_stack(
                &cpu, &plan);
        if (exit_result != STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK)
            fprintf(stderr, "RtlUnwind exit decoder failed: %u\\n",
                    (unsigned)exit_result);
        assert(exit_result == STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK);
        assert(plan.exit_unwind == 1u);
        assert(plan.target_frame_guest_va == 0u);
        assert(plan.target_ip_guest_va == 0u);
        assert(plan.return_value == 0x55AAu);
        assert(plan.frame_count == 2u);
        assert(plan.frames[0].guest_va == 0x02001000u);
        assert(plan.frames[1].guest_va == target_frame);
    }

    /* The stdcall argument block must remain wholly within the guest stack. */
    cpu.esp = stack_base - 16u;
    assert(stronghold_win32_seh_build_unwind_plan_from_call_stack(
        &cpu, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALL_STACK_UNAVAILABLE);

    free(arena);
}

static void test_raise_exception_call_stack_decoder(void)
{
    const size_t arena_size = 0x00200000u;
    uint8_t *arena = calloc(1u, arena_size);
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdWin32SehRaiseRequest request;
    const uint32_t tib_va = 0x00401000u;
    const uint32_t stack_base = 0x00440000u;
    const uint32_t stack_limit = 0x00402000u;
    const uint32_t parameter_va = 0x00580000u;
    const uint32_t parameter_values[3] = {
        0x19930520u, 0x11111111u, 0x22222222u
    };
    const uint8_t raise_call[6] = {
        0xFFu, 0x15u, 0x1Cu, 0x21u, 0x55u, 0x00u
    };
    uint32_t value = 0u;

    assert(arena != NULL);
    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, arena_size));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.fs_base = tib_va;
    cpu.esp = 0x0043F000u;
    cpu.seh_scratch_base = 0x005F0000u;
    cpu.seh_scratch_size = 0x10000u;
    cpu.seh_scratch_top = 0x00600000u;
    assert(stronghold_guest_write32(
        &memory, tib_va + STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET,
        stack_base));
    assert(stronghold_guest_write32(
        &memory, tib_va + STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET,
        stack_limit));
    assert(stronghold_guest_write32(
        &memory, tib_va, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    for (uint32_t i = 0u; i < 3u; ++i) {
        assert(stronghold_guest_write32(
            &memory, parameter_va + i * 4u, parameter_values[i]));
    }

    /* First verified MSVC C++ RaiseException callsite at 0x00537031. */
    assert(stronghold_guest_write_bytes(&memory, 0x00537031u,
                                        raise_call, sizeof(raise_call)));
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00537037u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0xE06D7363u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 8u, 1u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 12u, 3u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 16u, parameter_va));
    cpu.eip = 0x0055211Cu; /* HLE thunk, not the guest caller's saved EIP. */
    memset(&request, 0xA5, sizeof(request));
    assert(stronghold_win32_seh_build_raise_request_from_call_stack(
        &cpu, &request) == STRONGHOLD_WIN32_SEH_RAISE_REQUEST_OK);
    assert(request.call_guest_va == 0x00537031u);
    assert(request.return_guest_va == 0x00537037u);
    assert(request.exception_code == 0xE06D7363u);
    assert(request.exception_flags == 1u);
    assert(request.parameter_count == 3u);
    assert(request.exception_information_guest_va == parameter_va);
    assert(request.frame.active == 1u);
    assert(cpu.esp == request.frame.handler_esp);
    assert(stronghold_guest_read32(
        &memory,
        request.frame.context_guest_va + STRONGHOLD_WIN32_X86_CONTEXT_EIP_OFFSET,
        &value));
    assert(value == 0x00537037u);
    assert(stronghold_guest_read32(
        &memory, request.frame.exception_record_guest_va, &value));
    assert(value == 0xE06D7363u);
    assert(stronghold_guest_read32(
        &memory, request.frame.exception_record_guest_va + 0x04u, &value));
    assert(value == 1u);
    for (uint32_t i = 0u; i < 3u; ++i) {
        assert(stronghold_guest_read32(
            &memory, request.frame.exception_record_guest_va + 0x14u + i * 4u,
            &value));
        assert(value == parameter_values[i]);
    }
    assert(stronghold_win32_seh_release_exception_frame(
        &cpu, &request.frame) == STRONGHOLD_WIN32_SEH_FRAME_OK);
    assert(cpu.esp == 0x0043F000u);

    /* Second, FPU-originated callsite at 0x0054CB5A uses the same IAT slot. */
    cpu.esp = 0x0043E000u;
    cpu.eip = 0x0055211Cu;
    assert(stronghold_guest_write_bytes(&memory, 0x0054CB5Au,
                                        raise_call, sizeof(raise_call)));
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x0054CB60u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0xC0000090u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 8u, 0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 12u, 2u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 16u, parameter_va));
    assert(stronghold_win32_seh_build_raise_request_from_call_stack(
        &cpu, &request) == STRONGHOLD_WIN32_SEH_RAISE_REQUEST_OK);
    assert(request.call_guest_va == 0x0054CB5Au);
    assert(request.exception_code == 0xC0000090u);
    assert(request.exception_flags == 0u);
    assert(request.parameter_count == 2u);
    assert(stronghold_guest_read32(
        &memory,
        request.frame.context_guest_va + STRONGHOLD_WIN32_X86_CONTEXT_EIP_OFFSET,
        &value));
    assert(value == 0x0054CB60u);
    assert(stronghold_guest_read32(
        &memory, request.frame.exception_record_guest_va + 0x14u, &value));
    assert(value == parameter_values[0]);
    assert(stronghold_win32_seh_release_exception_frame(
        &cpu, &request.frame) == STRONGHOLD_WIN32_SEH_FRAME_OK);
    assert(cpu.esp == 0x0043E000u);

    /* A return address not tied to either locked-PE CALL site is rejected. */
    cpu.esp = 0x0043D000u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00537038u));
    memset(&request, 0x5Au, sizeof(request));
    StrongholdWin32SehRaiseRequest untouched = request;
    assert(stronghold_win32_seh_build_raise_request_from_call_stack(
        &cpu, &request) ==
        STRONGHOLD_WIN32_SEH_RAISE_REQUEST_CALLSITE_UNVERIFIED);
    assert(memcmp(&request, &untouched, sizeof(request)) == 0);
    assert(cpu.esp == 0x0043D000u);

    /* Parameter count and guest parameter range fail closed before allocation. */
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00537037u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 1u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 8u, 0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 12u, 16u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 16u, parameter_va));
    assert(stronghold_win32_seh_build_raise_request_from_call_stack(
        &cpu, &request) ==
        STRONGHOLD_WIN32_SEH_RAISE_REQUEST_PARAMETER_COUNT_INVALID);
    assert(cpu.esp == 0x0043D000u);

    assert(stronghold_guest_write32(&memory, cpu.esp + 12u, 2u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 16u, 0x005FFFFCu));
    assert(stronghold_win32_seh_build_raise_request_from_call_stack(
        &cpu, &request) ==
        STRONGHOLD_WIN32_SEH_RAISE_REQUEST_PARAMETER_ARRAY_UNMAPPED);
    assert(cpu.esp == 0x0043D000u);

    free(arena);
}

static void test_unwind_plan(void)
{
    uint8_t arena[0x4000] = { 0u };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdWin32SehUnwindPlan plan;
    StrongholdWin32SehUnwindPlan untouched;
    const uint32_t tib_va = 0x00401000u;
    const uint32_t frame_one = 0x00402000u;
    const uint32_t frame_two = 0x00402100u;
    const uint32_t exception_one = 0x00403000u;
    const uint32_t exception_two = 0x00403100u;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.fs_base = tib_va;
    cpu.esp = 0x00403FF0u;
    assert(stronghold_guest_write32(
        &memory, tib_va + STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET,
        0x00404000u));
    assert(stronghold_guest_write32(
        &memory, tib_va + STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET,
        0x00402000u));
    put_record(&memory, frame_one, frame_two, 0x00400500u);
    put_record(
        &memory, frame_two, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END,
        0x00400600u);
    assert(stronghold_x86_fs_write32(&cpu, 0u, frame_one));
    put_exception_record(&memory, exception_one, exception_two, 2u);
    put_exception_record(&memory, exception_two, 0u, 0u);

    /* Target is retained; only the newer head frame is unwound first. */
    assert(stronghold_win32_seh_build_unwind_plan(
        &cpu, frame_two, 0x00400800u, exception_one, 0xDEADBEEFu, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK);
    assert(plan.exit_unwind == 0u);
    assert(plan.target_frame_guest_va == frame_two);
    assert(plan.target_ip_guest_va == 0x00400800u);
    assert(plan.exception_record_guest_va == exception_one);
    assert(plan.return_value == 0xDEADBEEFu);
    assert(plan.frame_count == 1u);
    assert(plan.frames[0].guest_va == frame_one);
    assert(plan.frames[0].next_guest_va == frame_two);

    /* Targeting the current head performs no frame unwinds. */
    assert(stronghold_win32_seh_build_unwind_plan(
        &cpu, frame_one, 0u, 0u, 0u, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK);
    assert(plan.frame_count == 0u && plan.exit_unwind == 0u);

    /* A null TargetFrame is an exit-unwind and TargetIp is ignored. */
    assert(stronghold_win32_seh_build_unwind_plan(
        &cpu, 0u, 0xFFFFFFFFu, 0u, 0x12345678u, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK);
    assert(plan.exit_unwind == 1u);
    assert(plan.target_ip_guest_va == 0u);
    assert(plan.frame_count == 2u);
    assert(plan.frames[0].guest_va == frame_one);
    assert(plan.frames[1].guest_va == frame_two);

    /* A target frame must be an exact member of the current registration chain. */
    memset(&plan, 0xA5, sizeof(plan));
    untouched = plan;
    assert(stronghold_win32_seh_build_unwind_plan(
        &cpu, 0x00402080u, 0x00400800u, 0u, 0u, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_TARGET_NOT_FOUND);
    assert(memcmp(&plan, &untouched, sizeof(plan)) == 0);

    assert(stronghold_win32_seh_build_unwind_plan(
        &cpu, frame_two, 0x00800000u, 0u, 0u, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_TARGET_IP_UNMAPPED);

    /* A malformed parameter count is rejected before publishing a plan. */
    put_exception_record(&memory, exception_two, 0u, 16u);
    assert(stronghold_win32_seh_build_unwind_plan(
        &cpu, frame_two, 0x00400800u, exception_two, 0u, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_INVALID);

    /* Nested EXCEPTION_RECORD cycles and overlapping records are rejected. */
    put_exception_record(&memory, exception_two, exception_one, 0u);
    assert(stronghold_win32_seh_build_unwind_plan(
        &cpu, frame_two, 0x00400800u, exception_one, 0u, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_CYCLE);
    put_exception_record(&memory, exception_one, exception_one + 0x20u, 0u);
    assert(stronghold_win32_seh_build_unwind_plan(
        &cpu, frame_two, 0x00400800u, exception_one, 0u, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_OVERLAP);
    put_exception_record(&memory, exception_one, exception_two, 2u);
    put_exception_record(&memory, exception_two, 0u, 0u);

    /* An incomplete outer record is rejected without reading past the arena. */
    assert(stronghold_win32_seh_build_unwind_plan(
        &cpu, frame_two, 0x00400800u, 0x00403FC0u, 0u, &plan) ==
        STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_INVALID);
}

static void test_msvc_eh3_func_info_validation(void)
{
    enum {
        ARENA_BYTES = 0x4000u,
        FUNC_INFO = 0x00401000u,
        UNWIND_MAP = 0x00401100u,
        TRY_BLOCK_MAP = 0x00401200u,
        HANDLER_ARRAY = 0x00401300u,
        TYPE_DESCRIPTOR = 0x00401400u,
        ESTYPE_LIST = 0x00401500u,
        ESTYPE_ARRAY = 0x00401510u,
        ESTYPE_TYPE_DESCRIPTOR = 0x00401600u,
        FUNCLET_ONE = 0x00402000u,
        FUNCLET_TWO = 0x00402010u
    };
    uint8_t arena[ARENA_BYTES] = { 0u };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdWin32SehFuncInfoSummary summary;
    StrongholdWin32SehFuncInfoSummary untouched;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;

    /* Full 36-byte VC8 x86 EH3 FuncInfo:
     * magic, maxState, pUnwindMap, nTryBlocks, pTryBlockMap,
     * nIPMapEntries, pIPtoStateMap, pESTypeList, EHFlags. */
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x00u, 0x19930522u));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x04u, 1u));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x08u, UNWIND_MAP));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x0Cu, 1u));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x10u, TRY_BLOCK_MAP));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x14u, 0u));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x18u, 0u));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x1Cu, ESTYPE_LIST));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x20u, 1u));

    /* maxState=1 means one UnwindMapEntry: {toState=-1, action=funclet}. */
    assert(stronghold_guest_write32(&memory, UNWIND_MAP + 0x00u, UINT32_MAX));
    assert(stronghold_guest_write32(&memory, UNWIND_MAP + 0x04u, FUNCLET_ONE));

    /* TryBlockMapEntry is five DWORDs; each HandlerType is four DWORDs. */
    assert(stronghold_guest_write32(&memory, TRY_BLOCK_MAP + 0x00u, 0u));
    assert(stronghold_guest_write32(&memory, TRY_BLOCK_MAP + 0x04u, 0u));
    assert(stronghold_guest_write32(&memory, TRY_BLOCK_MAP + 0x08u, 1u));
    assert(stronghold_guest_write32(&memory, TRY_BLOCK_MAP + 0x0Cu, 1u));
    assert(stronghold_guest_write32(&memory, TRY_BLOCK_MAP + 0x10u, HANDLER_ARRAY));
    assert(stronghold_guest_write32(&memory, HANDLER_ARRAY + 0x00u, 0x40u));
    assert(stronghold_guest_write32(&memory, HANDLER_ARRAY + 0x04u, TYPE_DESCRIPTOR));
    assert(stronghold_guest_write32(&memory, HANDLER_ARRAY + 0x08u, 0u));
    assert(stronghold_guest_write32(&memory, HANDLER_ARRAY + 0x0Cu, FUNCLET_TWO));

    /* ESTypeList is {signed nCount, HandlerType*}; exercise one type entry. */
    assert(stronghold_guest_write32(&memory, ESTYPE_LIST + 0x00u, 1u));
    assert(stronghold_guest_write32(&memory, ESTYPE_LIST + 0x04u, ESTYPE_ARRAY));
    assert(stronghold_guest_write32(&memory, ESTYPE_ARRAY + 0x00u, 0u));
    assert(stronghold_guest_write32(
        &memory, ESTYPE_ARRAY + 0x04u, ESTYPE_TYPE_DESCRIPTOR));
    assert(stronghold_guest_write32(&memory, ESTYPE_ARRAY + 0x08u, 0u));
    assert(stronghold_guest_write32(&memory, ESTYPE_ARRAY + 0x0Cu, 0u));

    memset(&summary, 0xA5, sizeof(summary));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) == STRONGHOLD_WIN32_SEH_FUNC_INFO_OK);
    assert(summary.guest_va == FUNC_INFO);
    assert(summary.magic == 0x19930522u);
    assert(summary.max_state == 1);
    assert(summary.unwind_map_guest_va == UNWIND_MAP);
    assert(summary.unwind_map_count == 1u);
    assert(summary.try_block_map_guest_va == TRY_BLOCK_MAP);
    assert(summary.try_block_count == 1u);
    assert(summary.ip_to_state_map_guest_va == 0u);
    assert(summary.ip_to_state_count == 0u);
    assert(summary.estype_list_guest_va == ESTYPE_LIST);
    assert(summary.estype_list_count == 1u);
    assert(summary.eh_flags == 1u);
    assert(summary.total_catch_handlers == 1u);

    /* Unsupported magic, excessive maxState and unknown EHFlags fail closed. */
    untouched = summary;
    assert(stronghold_guest_write32(&memory, FUNC_INFO, 0x19930521u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_MAGIC);
    assert(memcmp(&summary, &untouched, sizeof(summary)) == 0);
    assert(stronghold_guest_write32(&memory, FUNC_INFO, 0x19930522u));
    assert(stronghold_guest_write32(
        &memory, FUNC_INFO + 0x04u,
        STRONGHOLD_WIN32_MSVC_EH_MAX_STATES + 1u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_COUNT);
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x04u, 1u));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x20u, 0x80000000u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_FLAGS);
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x20u, 1u));
    assert(memcmp(&summary, &untouched, sizeof(summary)) == 0);

    /* IP-to-state fields are reserved on x86 and must remain zero. */
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x14u, 1u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_UNSUPPORTED_X86_LAYOUT);
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x14u, 0u));
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x18u, 0x00401580u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_UNSUPPORTED_X86_LAYOUT);
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x18u, 0u));

    /* ESTypeList pointer/count/type entries are independently bounded. */
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x1Cu, 0x10000000u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER);
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x1Cu, ESTYPE_LIST));
    assert(stronghold_guest_write32(&memory, ESTYPE_LIST + 0x00u, UINT32_MAX));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_COUNT);
    assert(stronghold_guest_write32(&memory, ESTYPE_LIST + 0x00u, 1u));
    assert(stronghold_guest_write32(&memory, ESTYPE_LIST + 0x04u, 0x10000000u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER);
    assert(stronghold_guest_write32(&memory, ESTYPE_LIST + 0x04u, ESTYPE_ARRAY));
    assert(stronghold_guest_write32(
        &memory, ESTYPE_ARRAY + 0x04u, 0x10000000u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_HANDLER);
    assert(stronghold_guest_write32(
        &memory, ESTYPE_ARRAY + 0x04u, ESTYPE_TYPE_DESCRIPTOR));

    /* Unwind pointers, state transitions and action pointers are checked. */
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x08u, 0x10000000u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER);
    assert(stronghold_guest_write32(&memory, FUNC_INFO + 0x08u, UNWIND_MAP));
    assert(stronghold_guest_write32(&memory, UNWIND_MAP + 0x00u, 2u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_STATE);
    assert(stronghold_guest_write32(&memory, UNWIND_MAP + 0x00u, UINT32_MAX));
    assert(stronghold_guest_write32(&memory, UNWIND_MAP + 0x04u, 0x10000000u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER);
    assert(stronghold_guest_write32(&memory, UNWIND_MAP + 0x04u, FUNCLET_ONE));

    /* Try-block states and catch-handler targets are validated. */
    assert(stronghold_guest_write32(&memory, TRY_BLOCK_MAP + 0x00u, 2u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_STATE);
    assert(stronghold_guest_write32(&memory, TRY_BLOCK_MAP + 0x00u, 0u));
    assert(stronghold_guest_write32(
        &memory, HANDLER_ARRAY + 0x0Cu, 0x10000000u));
    assert(stronghold_win32_seh_validate_func_info(
        &cpu, FUNC_INFO, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_HANDLER);
    assert(stronghold_guest_write32(
        &memory, HANDLER_ARRAY + 0x0Cu, FUNCLET_TWO));

    assert(stronghold_win32_seh_validate_func_info(
        &cpu, 0x10000000u, &summary) ==
        STRONGHOLD_WIN32_SEH_FUNC_INFO_ACCESS_VIOLATION);
}



static uint32_t seh_test_disposition_one;
static uint32_t seh_test_disposition_two;
static uint16_t seh_test_stack_cleanup;
static uint32_t seh_test_expected_record;
static uint32_t seh_test_expected_context;
static uint32_t seh_test_expected_dispatcher;
static uint32_t seh_test_expected_local_establisher;
static uint32_t seh_test_local_disposition;

static void test_guest_seh_handler(StrongholdX86CpuState *cpu)
{
    uint32_t value = 0u;
    assert(cpu != NULL && cpu->memory != NULL);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 4u, &value));
    assert(value == seh_test_expected_record);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 8u, &value));
    assert(value == (cpu->eip == 0x00400800u
        ? 0x00403000u : 0x00403010u));
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 12u, &value));
    assert(value == seh_test_expected_context);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 16u, &value));
    assert(value == seh_test_expected_dispatcher);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 20u, &value));
    assert(value == (cpu->eip == 0x00400800u
        ? 0x00403000u : 0x00403010u));
    cpu->eax = cpu->eip == 0x00400800u
        ? seh_test_disposition_one : seh_test_disposition_two;
    assert(stronghold_x86_ret32(cpu, cpu->memory, seh_test_stack_cleanup));
}

static void test_guest_seh_local_handler(StrongholdX86CpuState *cpu)
{
    uint32_t value = 0u;
    assert(cpu != NULL && cpu->memory != NULL);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 4u, &value));
    assert(value == seh_test_expected_record);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 8u, &value));
    assert(value == seh_test_expected_local_establisher);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 12u, &value));
    assert(value == seh_test_expected_context);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 16u, &value));
    assert(value == seh_test_expected_dispatcher);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 20u, &value));
    assert(value == seh_test_expected_local_establisher);
    cpu->eax = seh_test_local_disposition;
    assert(stronghold_x86_ret32(cpu, cpu->memory, seh_test_stack_cleanup));
}

static void test_guest_seh_fault_handler(StrongholdX86CpuState *cpu)
{
    assert(cpu != NULL);
    cpu->eip = UINT32_C(0x0040080C);
    cpu->eax = UINT32_C(0x11111111);
    cpu->ebx = UINT32_C(0x22222222);
    cpu->ecx = UINT32_C(0x33333333);
    cpu->edx = UINT32_C(0x44444444);
    cpu->esi = UINT32_C(0x55555555);
    cpu->edi = UINT32_C(0x66666666);
    cpu->ebp = UINT32_C(0x77777777);
    cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
}

static void test_establisher_frame_resolution(void)
{
    uint32_t establisher = 0u;

    /* The only non-zero adjustment is tied to the byte-verified EH3 frame. */
    assert(stronghold_win32_seh_resolve_establisher_frame(
        UINT32_C(0x0053F3E0), UINT32_C(0x00100000), &establisher));
    assert(establisher == UINT32_C(0x00100010));

    /* Other handler layouts remain unchanged until independently verified. */
    assert(stronghold_win32_seh_resolve_establisher_frame(
        UINT32_C(0x00540FA4), UINT32_C(0x00100000), &establisher));
    assert(establisher == UINT32_C(0x00100000));

    /* Exact upper boundary is valid; arithmetic wrap must fail closed. */
    assert(stronghold_win32_seh_resolve_establisher_frame(
        UINT32_C(0x0053F3E0), UINT32_MAX - UINT32_C(0x10), &establisher));
    assert(establisher == UINT32_MAX);
    assert(!stronghold_win32_seh_resolve_establisher_frame(
        UINT32_C(0x0053F3E0), UINT32_MAX - UINT32_C(0x0F), &establisher));
    assert(!stronghold_win32_seh_resolve_establisher_frame(
        UINT32_C(0x0053F3E0), UINT32_C(0x00100000), NULL));
}

static void test_guest_handler_dispatch_and_search(void)
{
    enum {
        TIB_VA = 0x00401000u,
        STACK_LIMIT = 0x00402000u,
        STACK_BASE = 0x00404000u,
        FRAME_ONE = 0x00403000u,
        FRAME_TWO = 0x00403010u,
        HANDLER_ONE = 0x00400800u,
        HANDLER_TWO = 0x00400804u,
        FAULT_HANDLER = 0x00400808u,
        LOCKED_LOCAL_HANDLER = 0x0053F3E0u,
        RECORD_VA = 0x00402200u,
        CONTEXT_VA = 0x00402300u,
        DISPATCHER_VA = 0x00402400u,
        ORIGINAL_ESP = 0x00403FF0u,
        ARENA_BYTES = 0x160000u
    };
    /* Include the locked PE handler VA (0x0053F3E0) as well as the test stack. */
    uint8_t *arena = (uint8_t *)calloc(1u, ARENA_BYTES);
    assert(arena != NULL);
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdRecompEntry dispatch_storage[4];
    StrongholdRecompDispatch dispatch;
    StrongholdWin32SehSearchSummary summary;
    StrongholdX86CpuState before;
    uint32_t disposition = UINT32_MAX;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, ARENA_BYTES));
    assert(stronghold_recomp_dispatch_init(&dispatch, dispatch_storage, 4u));
    assert(stronghold_recomp_bind(
        &dispatch, HANDLER_ONE, test_guest_seh_handler) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, HANDLER_TWO, test_guest_seh_handler) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, LOCKED_LOCAL_HANDLER, test_guest_seh_local_handler) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch, FAULT_HANDLER, test_guest_seh_fault_handler) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.fs_base = TIB_VA;
    cpu.eip = 0x00537037u;
    cpu.esp = ORIGINAL_ESP;
    cpu.eax = 0xA1A2A3A4u;
    cpu.ebx = 0xB1B2B3B4u;
    cpu.ecx = 0xC1C2C3C4u;
    assert(stronghold_guest_write32(
        &memory, TIB_VA + STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET,
        STACK_BASE));
    assert(stronghold_guest_write32(
        &memory, TIB_VA + STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET,
        STACK_LIMIT));
    assert(stronghold_guest_write32(
        &memory, RECORD_VA, 0xE06D7363u));
    assert(stronghold_guest_write32(
        &memory, CONTEXT_VA,
        STRONGHOLD_WIN32_X86_CONTEXT_GUEST_FLAGS));

    seh_test_expected_record = RECORD_VA;
    seh_test_expected_context = CONTEXT_VA;
    seh_test_expected_dispatcher = DISPATCHER_VA;
    assert(stronghold_guest_memory_contains(
        &memory, DISPATCHER_VA, STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES));
    seh_test_disposition_one =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    seh_test_disposition_two =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;

    /* A translated cdecl handler returns to the private sentinel. */
    seh_test_stack_cleanup = 0u;
    before = cpu;
    assert(stronghold_win32_seh_invoke_guest_handler(
        &cpu, HANDLER_ONE, RECORD_VA, FRAME_ONE, CONTEXT_VA, DISPATCHER_VA,
        &disposition) == STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);
    assert(disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH);
    assert(memcmp(&cpu, &before, sizeof(cpu)) == 0);
    StrongholdWin32SehHandlerDiagnostic diagnostic;
    assert(stronghold_win32_seh_get_last_handler_diagnostic(
        &diagnostic));
    assert(diagnostic.handler_guest_va == HANDLER_ONE);
    assert(diagnostic.exception_record_guest_va == RECORD_VA);
    assert(diagnostic.establisher_frame_guest_va == FRAME_ONE);
    assert(diagnostic.context_guest_va == CONTEXT_VA);
    assert(diagnostic.dispatcher_context_guest_va == DISPATCHER_VA);
    assert(diagnostic.stack_base == STACK_BASE);
    assert(diagnostic.stack_limit == STACK_LIMIT);
    assert(diagnostic.old_sp == ORIGINAL_ESP);
    assert(diagnostic.call_sp == ORIGINAL_ESP - 24u);
    assert(diagnostic.dispatch_status == STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);
    assert(diagnostic.returned_to_sentinel == 1u);
    assert(diagnostic.stack_balanced == 1u);

    /* The locked PE's local CRT handler has a verified frame window [-4,+0x10).
     * Its registration is an immediate PUSH at 0x0053F384, not a CALL edge. */
    disposition = UINT32_MAX;
    seh_test_expected_local_establisher = FRAME_TWO;
    seh_test_local_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    StrongholdWin32SehHandlerCallResult local_handler_result =
        stronghold_win32_seh_invoke_guest_handler(
            &cpu, LOCKED_LOCAL_HANDLER, RECORD_VA, FRAME_TWO, CONTEXT_VA,
            DISPATCHER_VA, &disposition);
    assert(stronghold_win32_seh_get_last_handler_diagnostic(&diagnostic));
    if (local_handler_result != STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK) {
        fprintf(stderr,
            "local CRT SEH handler failed: result=%d status=%d exception=0x%08X "
            "frame=0x%08X range=[%d,%d) old_sp=0x%08X call_sp=0x%08X "
            "return_eip=0x%08X return_esp=0x%08X\\n",
            (int)local_handler_result, (int)diagnostic.dispatch_status,
            diagnostic.exception_code, diagnostic.establisher_frame_guest_va,
            diagnostic.frame_minimum_offset,
            diagnostic.frame_maximum_offset_exclusive,
            diagnostic.old_sp, diagnostic.call_sp,
            diagnostic.return_eip, diagnostic.return_esp);
    }
    assert(local_handler_result == STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);
    assert(diagnostic.handler_guest_va == LOCKED_LOCAL_HANDLER);
    assert(diagnostic.frame_minimum_offset == -4);
    assert(diagnostic.frame_maximum_offset_exclusive == 0x10);

    /* A failing translated handler must expose its real fault registers in
     * diagnostics even though the caller CPU state is rolled back. */
    cpu.exception_code = 0u;
    before = cpu;
    const StrongholdWin32SehHandlerCallResult fault_result =
        stronghold_win32_seh_invoke_guest_handler(
            &cpu, FAULT_HANDLER, RECORD_VA, FRAME_ONE, CONTEXT_VA,
            DISPATCHER_VA, &disposition);
    assert(fault_result == STRONGHOLD_WIN32_SEH_HANDLER_CALL_DISPATCH_FAILED);
    assert(stronghold_win32_seh_get_last_handler_diagnostic(&diagnostic));
    assert(diagnostic.fault_eip == UINT32_C(0x0040080C));
    assert(diagnostic.fault_esp == ORIGINAL_ESP - 24u);
    assert(diagnostic.fault_eax == UINT32_C(0x11111111));
    assert(diagnostic.fault_ebx == UINT32_C(0x22222222));
    assert(diagnostic.fault_ecx == UINT32_C(0x33333333));
    assert(diagnostic.fault_edx == UINT32_C(0x44444444));
    assert(diagnostic.fault_esi == UINT32_C(0x55555555));
    assert(diagnostic.fault_edi == UINT32_C(0x66666666));
    assert(diagnostic.fault_ebp == UINT32_C(0x77777777));
    assert(diagnostic.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);
    assert(cpu.eip == before.eip && cpu.esp == before.esp);
    assert(cpu.eax == before.eax && cpu.ebx == before.ebx);
    assert(cpu.ecx == before.ecx && cpu.edx == before.edx);
    assert(cpu.esi == before.esi && cpu.edi == before.edi);
    assert(cpu.ebp == before.ebp);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);
    cpu.exception_code = 0u;

    /* The same call contract also accepts a stdcall callee-cleaned stack. */
    seh_test_stack_cleanup = 16u;
    disposition = UINT32_MAX;
    assert(stronghold_win32_seh_invoke_guest_handler(
        &cpu, HANDLER_ONE, RECORD_VA, FRAME_ONE, CONTEXT_VA, DISPATCHER_VA,
        &disposition) == STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);
    assert(disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH);
    assert(memcmp(&cpu, &before, sizeof(cpu)) == 0);

    /* A five-argument stdcall helper may clean the compatibility slot too. */
    seh_test_stack_cleanup = 20u;
    disposition = UINT32_MAX;
    assert(stronghold_win32_seh_invoke_guest_handler(
        &cpu, HANDLER_ONE, RECORD_VA, FRAME_ONE, CONTEXT_VA, DISPATCHER_VA,
        &disposition) == STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);
    assert(disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH);
    assert(memcmp(&cpu, &before, sizeof(cpu)) == 0);

    /* Two registration records are searched in the order found at FS:[0]. */
    seh_test_stack_cleanup = 0u;
    assert(stronghold_guest_write32(&memory, FRAME_ONE, FRAME_TWO));
    assert(stronghold_guest_write32(&memory, FRAME_ONE + 4u, HANDLER_ONE));
    assert(stronghold_guest_write32(
        &memory, FRAME_TWO, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    assert(stronghold_guest_write32(&memory, FRAME_TWO + 4u, HANDLER_TWO));
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));

    memset(&summary, 0, sizeof(summary));
    seh_test_expected_dispatcher = DISPATCHER_VA;
    assert(stronghold_win32_seh_dispatch_search(
        &cpu, RECORD_VA, CONTEXT_VA, DISPATCHER_VA, &summary) ==
        STRONGHOLD_WIN32_SEH_SEARCH_OK);
    assert(summary.frames_examined == 2u);
    assert(summary.disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH);
    assert(summary.handler_guest_va == 0u);
    assert(summary.registration_guest_va == 0u);
    assert(cpu.esp == ORIGINAL_ESP);

    /* A continue-execution disposition is attributed to the second frame. */
    seh_test_disposition_one =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    seh_test_disposition_two =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_EXECUTION;
    assert(stronghold_win32_seh_dispatch_search(
        &cpu, RECORD_VA, CONTEXT_VA, DISPATCHER_VA, &summary) ==
        STRONGHOLD_WIN32_SEH_SEARCH_OK);
    assert(summary.frames_examined == 2u);
    assert(summary.disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_EXECUTION);
    assert(summary.handler_guest_va == HANDLER_TWO);
    assert(summary.registration_guest_va == FRAME_TWO);
    assert(cpu.esp == ORIGINAL_ESP);
    assert(stronghold_win32_seh_get_last_handler_diagnostic(
        &diagnostic));
    assert(diagnostic.handler_guest_va == HANDLER_TWO);
    assert(diagnostic.establisher_frame_guest_va == FRAME_TWO);
    assert(diagnostic.dispatch_status == STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);

    /*
     * The EH3 registration record is EBP-0x10 for the locked CRT handler.
     * Search must pass the compiler EBP as EstablisherFrame while retaining
     * the original FS:[0] record address in the search summary.
     */
    assert(stronghold_guest_write32(
        &memory, FRAME_TWO + 4u, LOCKED_LOCAL_HANDLER));
    seh_test_disposition_one =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    seh_test_expected_local_establisher = FRAME_TWO + 0x10u;
    seh_test_local_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_EXECUTION;
    assert(stronghold_win32_seh_dispatch_search(
        &cpu, RECORD_VA, CONTEXT_VA, DISPATCHER_VA, &summary) ==
        STRONGHOLD_WIN32_SEH_SEARCH_OK);
    assert(summary.frames_examined == 2u);
    assert(summary.disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_EXECUTION);
    assert(summary.handler_guest_va == LOCKED_LOCAL_HANDLER);
    assert(summary.registration_guest_va == FRAME_TWO);
    assert(stronghold_win32_seh_get_last_handler_diagnostic(
        &diagnostic));
    assert(diagnostic.establisher_frame_guest_va == FRAME_TWO + 0x10u);
    assert(cpu.esp == ORIGINAL_ESP);

    /* Nested/collided unwind is not silently interpreted as search/continue. */
    seh_test_disposition_one =
        STRONGHOLD_WIN32_SEH_DISPOSITION_NESTED_EXCEPTION;
    seh_test_disposition_two =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    memset(&summary, 0xA5, sizeof(summary));
    StrongholdWin32SehSearchSummary prior = summary;
    assert(stronghold_win32_seh_dispatch_search(
        &cpu, RECORD_VA, CONTEXT_VA, DISPATCHER_VA, &summary) ==
        STRONGHOLD_WIN32_SEH_SEARCH_UNSUPPORTED_DISPOSITION);
    assert(memcmp(&summary, &prior, sizeof(summary)) == 0);
    assert(cpu.exception_code == 0u);

    /* The context loader restores only the advertised integer/control fields. */
    const uint32_t resumed_esp = 0x00403E00u;
    assert(stronghold_guest_write32(
        &memory, CONTEXT_VA + STRONGHOLD_WIN32_X86_CONTEXT_FLAGS_OFFSET,
        STRONGHOLD_WIN32_X86_CONTEXT_GUEST_FLAGS));
    assert(stronghold_guest_write32(
        &memory, CONTEXT_VA + STRONGHOLD_WIN32_X86_CONTEXT_EAX_OFFSET,
        0x11111111u));
    assert(stronghold_guest_write32(
        &memory, CONTEXT_VA + STRONGHOLD_WIN32_X86_CONTEXT_EBX_OFFSET,
        0x22222222u));
    assert(stronghold_guest_write32(
        &memory, CONTEXT_VA + STRONGHOLD_WIN32_X86_CONTEXT_EIP_OFFSET,
        HANDLER_ONE));
    assert(stronghold_guest_write32(
        &memory, CONTEXT_VA + STRONGHOLD_WIN32_X86_CONTEXT_ESP_OFFSET,
        resumed_esp));
    assert(stronghold_guest_write32(
        &memory, CONTEXT_VA + STRONGHOLD_WIN32_X86_CONTEXT_EFLAGS_OFFSET,
        STRONGHOLD_X86_FIXED | STRONGHOLD_X86_ZF));
    assert(stronghold_win32_seh_restore_guest_context(&cpu, CONTEXT_VA));
    assert(cpu.eip == HANDLER_ONE);
    assert(cpu.esp == resumed_esp);
    assert(cpu.eax == 0x11111111u);
    assert(cpu.ebx == 0x22222222u);
    assert(cpu.zf == 1u);
    free(arena);
}

int main(void)
{
    test_exception_state_materialization();
    test_exception_frame_stack_lifecycle();
    test_unwind_plan();
    test_rtl_unwind_call_stack_decoder();
    test_raise_exception_call_stack_decoder();
    test_msvc_eh3_func_info_validation();

    uint8_t arena[0x4000] = { 0u };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdWin32SehRegistrationRecord records[2] = {
        { 0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu },
        { 0xDDDDDDDDu, 0xEEEEEEEEu, 0xFFFFFFFFu }
    };
    size_t record_count = 99u;
    enum {
        GUEST_BASE = 0x00400000u,
        TIB_VA = 0x00401000u,
        FRAME_ONE = 0x00402000u,
        FRAME_TWO = 0x00402100u,
        HANDLER_ONE = 0x00400500u,
        HANDLER_TWO = 0x00400600u
    };

    assert(stronghold_guest_memory_init(
        &memory, arena, GUEST_BASE, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.fs_base = TIB_VA;
    cpu.esp = 0x00403FF0u;
    assert(stronghold_guest_write32(&memory, TIB_VA + 0x04u, 0x00404000u));
    assert(stronghold_guest_write32(&memory, TIB_VA + 0x08u, 0x00402000u));

    /* A fresh NT_TIB has the documented empty-chain sentinel and stack bounds. */
    assert(stronghold_x86_fs_write32(
        &cpu, 0u, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) == STRONGHOLD_WIN32_SEH_WALK_OK);
    assert(record_count == 0u);

    /* Two nested stack records are returned in handler-search order. */
    put_record(&memory, FRAME_ONE, FRAME_TWO, HANDLER_ONE);
    put_record(
        &memory, FRAME_TWO,
        STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END, HANDLER_TWO);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));

    StrongholdWin32SehRegistrationRecord too_small[1] = {
        { 0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu }
    };
    record_count = 0u;
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, too_small, 1u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CAPACITY);
    assert(record_count == 2u);
    assert(too_small[0].guest_va == 0xAAAAAAAAu);

    record_count = 0u;
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) == STRONGHOLD_WIN32_SEH_WALK_OK);
    assert(record_count == 2u);
    assert(records[0].guest_va == FRAME_ONE);
    assert(records[0].next_guest_va == FRAME_TWO);
    assert(records[0].handler_guest_va == HANDLER_ONE);
    assert(records[1].guest_va == FRAME_TWO);
    assert(records[1].next_guest_va ==
           STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END);
    assert(records[1].handler_guest_va == HANDLER_TWO);
    assert(cpu.exception_code == 0u);

    /* Validly mapped memory outside [StackLimit, StackBase) is not a stack
     * registration record and must fail closed before it is dereferenced. */
    const uint32_t outside_frame = 0x00401F00u;
    put_record(&memory, outside_frame,
        STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END, HANDLER_ONE);
    assert(stronghold_x86_fs_write32(&cpu, 0u, outside_frame));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_FRAME_OUTSIDE_STACK);

    /* Missing or malformed NT_TIB stack bounds prevent any chain walk. */
    assert(stronghold_guest_write32(&memory, TIB_VA + 0x04u, 0u));
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_STACK_BOUNDS_UNAVAILABLE);
    assert(stronghold_guest_write32(&memory, TIB_VA + 0x04u, 0x00404000u));
    cpu.esp = 0x00401FF0u;
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_STACK_BOUNDS_UNAVAILABLE);
    cpu.esp = 0x00403FF0u;

    /* Self-links, backward links and cycles cannot be mistaken for a valid
     * downward-growing x86 stack registration chain. */
    put_record(&memory, FRAME_ONE, FRAME_ONE, HANDLER_ONE);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN);

    /* A 4-byte-aligned successor at +4 overlaps the current Handler field. */
    put_record(&memory, FRAME_ONE, FRAME_ONE + 4u, HANDLER_ONE);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN);

    put_record(&memory, FRAME_ONE, FRAME_TWO, HANDLER_ONE);
    put_record(&memory, FRAME_TWO, FRAME_ONE, HANDLER_TWO);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN);

    /* The walk is strictly bounded even for a syntactically valid chain. */
    for (uint32_t i = 0u;
         i <= STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES;
         ++i) {
        const uint32_t current = FRAME_ONE + i * 8u;
        const uint32_t next = i == STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES
            ? STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END
            : current + 8u;
        put_record(&memory, current, next, HANDLER_ONE);
    }
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_TOO_DEEP);
    assert(record_count == 0u);

    /* A record must be 4-byte aligned and fully guest-mapped. */
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE + 1u));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN);
    assert(stronghold_x86_fs_write32(&cpu, 0u, GUEST_BASE + 0x4000u));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_FRAME_OUTSIDE_STACK);
    /* Stack metadata rejects this before any guest-memory read occurs. */
    assert(cpu.exception_code == 0u);

    /* Handler code pointers must also refer to mapped guest memory. */
    cpu.exception_code = 0u;
    put_record(
        &memory, FRAME_ONE,
        STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END, 0x10000000u);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);

    /* Missing FS initialization fails closed at the TIB read. */
    cpu.exception_code = 0u;
    cpu.fs_base = 0u;
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);

    test_establisher_frame_resolution();
    test_guest_handler_dispatch_and_search();

    puts("win32_seh: PASS");
    return 0;
}
