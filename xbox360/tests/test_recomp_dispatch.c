#include "recomp_dispatch.h"
#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>

enum { STRESS_FUNCTION_COUNT = 1559, STRESS_GAME_FUNCTIONS = 1200 };

static void generated_entry_a(StrongholdX86CpuState *cpu)
{
    cpu->gpr[STRONGHOLD_X86_EAX] = 0x12345678u;
    cpu->eip = 0x00401005u;
}

static void generated_entry_b(StrongholdX86CpuState *cpu)
{
    cpu->gpr[STRONGHOLD_X86_EBX] ^= 0xFFu;
}

static void generated_entry_counter(StrongholdX86CpuState *cpu)
{
    ++cpu->gpr[STRONGHOLD_X86_EAX];
}

static uint32_t recursive_guest_target;
static uint32_t recursive_active_trace_seen;

static void generated_entry_recursive(StrongholdX86CpuState *cpu)
{
    (void)stronghold_recomp_dispatch_call(cpu, recursive_guest_target);
    recursive_active_trace_seen = cpu->dispatch_active_trace[
        (STRONGHOLD_X86_MAX_DISPATCH_DEPTH - 1u) %
        STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY];
}

static void generated_entry_trace_noop(StrongholdX86CpuState *cpu)
{
    cpu->gpr[STRONGHOLD_X86_EAX] = 0xA5A5A5A5u;
}

static void generated_entry_crt_cleanup_funclet(StrongholdX86CpuState *cpu)
{
    /* The original local cleanup funclet uses these as scratch registers. */
    cpu->ebx = 1u;
    cpu->esi = UINT32_C(0x48450001);
    cpu->edi = 0u;
    cpu->eax = UINT32_MAX;
}

static void test_crt_cleanup_funclet_preserves_live_registers(void)
{
    StrongholdRecompDispatch dispatch;
    StrongholdRecompEntry storage[1];
    StrongholdX86CpuState cpu;

    assert(stronghold_recomp_dispatch_init(&dispatch, storage, 1u));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_bind(
        &dispatch, UINT32_C(0x00542706),
        generated_entry_crt_cleanup_funclet) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    cpu.dispatch = &dispatch;
    cpu.ebx = UINT32_C(0x00000000);
    cpu.esi = UINT32_C(0x030FFBE8);
    cpu.edi = UINT32_C(0x00000100);

    assert(stronghold_recomp_dispatch_call(
        &cpu, UINT32_C(0x00542706)));
    assert(cpu.eax == UINT32_MAX);
    assert(cpu.ebx == UINT32_C(0x00000000));
    assert(cpu.esi == UINT32_C(0x030FFBE8));
    assert(cpu.edi == UINT32_C(0x00000100));
    assert(cpu.exception_code == 0u);
}


static void test_unknown_dispatch_fails_closed(void)
{
    StrongholdRecompDispatch dispatch;
    StrongholdRecompEntry storage[1];
    StrongholdX86CpuState cpu;
    const uint32_t missing_target = UINT32_C(0x00536B14);

    assert(stronghold_recomp_dispatch_init(&dispatch, storage, 1u));
    stronghold_x86_cpu_reset(&cpu);
    cpu.dispatch = &dispatch;

    /* Unknown CALL/JMP targets become explicit unsupported guest faults. */
    assert(!stronghold_recomp_dispatch_call(&cpu, missing_target));
    assert(cpu.eip == missing_target);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_UNSUPPORTED);
    assert(cpu.dispatch_fault_va == missing_target);
    assert(cpu.dispatch_fault_depth == 0u);

    /* A missing dispatch table is equally fail-closed. */
    stronghold_x86_cpu_reset(&cpu);
    assert(!stronghold_recomp_dispatch_call(&cpu, missing_target));
    assert(cpu.eip == missing_target);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_UNSUPPORTED);
    assert(cpu.dispatch_fault_va == missing_target);
    assert(cpu.dispatch_fault_depth == 0u);
}

static void test_dispatch_stack_argument_trace(void)
{
    uint8_t arena[128] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdRecompDispatch dispatch;
    StrongholdRecompEntry storage[1];
    StrongholdX86CpuState cpu;
    const uint32_t stack = 0x00400040u;
    const uint32_t target = 0x0053F2E0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    /* ESP at a CALL target points to the return address, then arguments. */
    assert(stronghold_guest_write32(&memory, stack, 0x00401000u));
    assert(stronghold_guest_write32(&memory, stack + 4u, 0x00403000u));
    assert(stronghold_guest_write32(&memory, stack + 8u, 0u));
    assert(stronghold_guest_write32(&memory, stack + 12u, 0x12345678u));
    assert(stronghold_recomp_dispatch_init(&dispatch, storage, 1u));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.esp = stack;
    assert(stronghold_recomp_bind(
        &dispatch, target, generated_entry_trace_noop) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_invoke(&dispatch, target, &cpu) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    const uint32_t slot =
        (cpu.dispatch_trace_total - 1u) %
        STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
    assert(cpu.dispatch_trace[slot] == target);
    assert(cpu.dispatch_trace_stack_read_mask_before[slot] == 0xFFu);
    assert(cpu.dispatch_trace_stack_words_before[slot][0] == 0x00401000u);
    assert(cpu.dispatch_trace_stack_words_before[slot][1] == 0x00403000u);
    assert(cpu.dispatch_trace_stack_words_before[slot][2] == 0u);
    assert(cpu.dispatch_trace_stack_words_before[slot][3] == 0x12345678u);
    for (size_t i = 4u; i < STRONGHOLD_X86_DISPATCH_TRACE_STACK_WORDS; ++i)
        assert(cpu.dispatch_trace_stack_words_before[slot][i] == 0u);
}

static void test_dispatch_depth_trace(void)
{
    enum { RECURSIVE_TARGET = 0x0053F384u };
    StrongholdRecompDispatch dispatch;
    StrongholdRecompEntry storage[1];
    StrongholdX86CpuState cpu;
    assert(stronghold_recomp_dispatch_init(&dispatch, storage, 1u));
    stronghold_x86_cpu_reset(&cpu);
    recursive_guest_target = RECURSIVE_TARGET;
    recursive_active_trace_seen = 0u;
    assert(stronghold_recomp_bind(
        &dispatch, RECURSIVE_TARGET, generated_entry_recursive) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    cpu.dispatch = &dispatch;
    cpu.dispatch_depth = STRONGHOLD_X86_MAX_DISPATCH_DEPTH - 1u;

    assert(stronghold_recomp_invoke(
        &dispatch, RECURSIVE_TARGET, &cpu) == STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == UINT32_C(0xC00000FD));
    assert(cpu.dispatch_fault_va == RECURSIVE_TARGET);
    assert(cpu.dispatch_fault_depth == STRONGHOLD_X86_MAX_DISPATCH_DEPTH);
    assert(cpu.dispatch_trace_total == 2u);
    assert(cpu.dispatch_trace[0] == RECURSIVE_TARGET);
    assert(cpu.dispatch_trace[1] == RECURSIVE_TARGET);
    assert(recursive_active_trace_seen == RECURSIVE_TARGET);
    assert(cpu.dispatch_active_trace[
        (STRONGHOLD_X86_MAX_DISPATCH_DEPTH - 1u) %
        STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY] == 0u);
    assert(cpu.dispatch_depth ==
           STRONGHOLD_X86_MAX_DISPATCH_DEPTH - 1u);
}

static uint32_t stress_guest_va(size_t index)
{
    if (index < STRESS_GAME_FUNCTIONS)
        return UINT32_C(0x00400000) + (uint32_t)index * 4u;
    return UINT32_C(0x01000000) +
           (uint32_t)(index - STRESS_GAME_FUNCTIONS) * 4u;
}

static void assert_sorted(const StrongholdRecompDispatch *dispatch)
{
    for (size_t i = 1u; i < dispatch->count; ++i)
        assert(dispatch->entries[i - 1u].guest_va <
               dispatch->entries[i].guest_va);
}

static void test_sorted_lookup_and_mutation(void)
{
    StrongholdRecompDispatch dispatch;
    static StrongholdRecompEntry storage[STRESS_FUNCTION_COUNT];
    StrongholdX86CpuState cpu;

    assert(stronghold_recomp_dispatch_init(
        &dispatch, storage, STRESS_FUNCTION_COUNT));
    stronghold_x86_cpu_reset(&cpu);

    /* Bind the entire 1,559-function closure in descending VA order.
     * This exercises insertion at the front and both game/import address
     * ranges, then verifies each target through the binary-search path. */
    for (size_t n = STRESS_FUNCTION_COUNT; n > 0u; --n) {
        const size_t index = n - 1u;
        assert(stronghold_recomp_bind(
            &dispatch, stress_guest_va(index),
            generated_entry_counter) == STRONGHOLD_RECOMP_DISPATCH_OK);
    }
    assert(dispatch.count == STRESS_FUNCTION_COUNT);
    assert_sorted(&dispatch);

    assert(stronghold_recomp_bind(
        &dispatch, stress_guest_va(777u), generated_entry_counter) ==
        STRONGHOLD_RECOMP_DISPATCH_DUPLICATE);
    assert(stronghold_recomp_invoke(
        &dispatch, UINT32_C(0x7FFFFFFC), &cpu) ==
        STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND);

    for (size_t i = 0u; i < STRESS_FUNCTION_COUNT; ++i) {
        assert(stronghold_recomp_invoke(
            &dispatch, stress_guest_va(i), &cpu) ==
            STRONGHOLD_RECOMP_DISPATCH_OK);
    }
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == STRESS_FUNCTION_COUNT);
    assert(cpu.dispatch_depth == 0u);

    const uint32_t removed_va = stress_guest_va(777u);
    assert(stronghold_recomp_unbind(&dispatch, removed_va) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert_sorted(&dispatch);
    assert(stronghold_recomp_invoke(
        &dispatch, removed_va, &cpu) ==
        STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND);
    assert(stronghold_recomp_unbind(&dispatch, removed_va) ==
           STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND);

    assert(stronghold_recomp_bind(
        &dispatch, removed_va, generated_entry_counter) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert_sorted(&dispatch);
    assert(stronghold_recomp_invoke(
        &dispatch, removed_va, &cpu) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == STRESS_FUNCTION_COUNT + 1u);
}

int main(void)
{
    StrongholdRecompDispatch dispatch;
    StrongholdRecompEntry storage[3];
    StrongholdX86CpuState cpu;

    assert(stronghold_recomp_dispatch_init(&dispatch, storage, 3u));
    stronghold_x86_cpu_reset(&cpu);

    /* Mix code and import-stub address ranges; insertion must remain sorted. */
    assert(stronghold_recomp_bind(&dispatch, 0x01000010u,
                                  generated_entry_b) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(&dispatch, 0x00402000u,
                                  generated_entry_b) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(&dispatch, 0x00401000u,
                                  generated_entry_a) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert_sorted(&dispatch);

    assert(stronghold_recomp_bind(&dispatch, 0x00401000u,
                                  generated_entry_b) ==
           STRONGHOLD_RECOMP_DISPATCH_DUPLICATE);
    assert(stronghold_recomp_bind(&dispatch, 0x00403000u,
                                  generated_entry_b) ==
           STRONGHOLD_RECOMP_DISPATCH_FULL);

    assert(stronghold_recomp_invoke(&dispatch, 0x00401000u, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    cpu.eip = 0x00401000u;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x12345678u);
    assert(cpu.eip == 0x00401005u);
    assert(cpu.dispatch_trace_eax_after[
        (cpu.dispatch_trace_total - 1u) %
        STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY] == 0x12345678u);

    cpu.gpr[STRONGHOLD_X86_EBX] = 0xA5u;
    assert(stronghold_recomp_invoke(&dispatch, 0x00402000u, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.gpr[STRONGHOLD_X86_EBX] == 0x5Au);
    assert(stronghold_recomp_invoke(&dispatch, 0x01000010u, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.gpr[STRONGHOLD_X86_EBX] == 0xA5u);

    assert(stronghold_recomp_invoke(&dispatch, 0x00409999u, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND);
    assert(stronghold_recomp_invoke(&dispatch, 0x00401000u, NULL) ==
           STRONGHOLD_RECOMP_DISPATCH_INVALID);

    assert(stronghold_recomp_unbind(&dispatch, 0x00401000u) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert_sorted(&dispatch);
    assert(stronghold_recomp_unbind(&dispatch, 0x00401000u) ==
           STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND);
    assert(stronghold_recomp_invoke(&dispatch, 0x00402000u, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_unbind(&dispatch, 0x01000010u) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert_sorted(&dispatch);

    assert(!stronghold_recomp_dispatch_init(NULL, storage, 3u));
    assert(!stronghold_recomp_dispatch_init(&dispatch, NULL, 1u));

    test_sorted_lookup_and_mutation();
    test_dispatch_depth_trace();
    test_unknown_dispatch_fails_closed();
    test_dispatch_stack_argument_trace();
    test_crt_cleanup_funclet_preserves_live_registers();
    puts("recomp_dispatch: PASS sorted VA index, 1,559-target stress, depth, stack trace, fail-closed dispatch and CRT funclet ABI");
    return 0;
}
