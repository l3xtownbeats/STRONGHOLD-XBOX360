#include "recomp_dispatch.h"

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
    puts("recomp_dispatch: PASS sorted guest VA index and 1,559-target stress");
    return 0;
}
