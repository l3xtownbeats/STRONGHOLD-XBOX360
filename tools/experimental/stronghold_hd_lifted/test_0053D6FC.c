#include "../pcrecomp_abi/recomp_pcrecomp_abi_guestmem.h"

#include <assert.h>
#include <stdio.h>

void stronghold_hd_sub_53D6FC(CPU *c);

enum {
    TEST_IMAGE_BASE = 0x00400000u,
    TEST_IMAGE_SIZE = 0x00250000u,
    TEST_SMALL_IMAGE_SIZE = 0x00200000u,
    TEST_STACK = 0x00400100u,
    TEST_RETURN = 0x00401234u,
    TEST_FUNCTION = 0x0053D6FCu,
    TEST_TABLE = 0x0063EB50u
};

static void run_case(StrongholdX86CpuState *cpu,
                     StrongholdGuestMemory *memory,
                     StrongholdRecompDispatch *dispatch,
                     uint32_t input, uint32_t expected_eax,
                     uint32_t expected_ecx)
{
    assert(stronghold_guest_write32(memory, TEST_STACK, TEST_RETURN));
    assert(stronghold_guest_write32(memory, TEST_STACK + 4u, input));
    cpu->esp = TEST_STACK;
    cpu->eip = TEST_FUNCTION;
    cpu->exception_code = 0u;
    cpu->cf = 0u;
    cpu->pf = 0u;
    cpu->af = 0u;
    cpu->zf = 0u;
    cpu->sf = 0u;
    cpu->of = 0u;

    assert(stronghold_recomp_step(dispatch, cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->eax == expected_eax);
    assert(cpu->ecx == expected_ecx);
    assert(cpu->eip == TEST_RETURN);
    assert(cpu->esp == TEST_STACK + 4u);
    assert(cpu->dispatch_depth == 0u);
    assert(cpu->exception_code == 0u);
}

int main(void)
{
    static uint8_t arena[TEST_IMAGE_SIZE];
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdRecompEntry entries[1];
    StrongholdRecompDispatch dispatch;

    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_IMAGE_BASE, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_dispatch_init(&dispatch, entries, 1u) != 0);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    assert(stronghold_recomp_bind(
        &dispatch, TEST_FUNCTION, stronghold_hd_sub_53D6FC) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    for (uint32_t i = 0u; i < 0x2Du; ++i) {
        assert(stronghold_guest_write32(
            &memory, TEST_TABLE + i * 8u, 0xFFFFFFFFu));
        assert(stronghold_guest_write32(
            &memory, TEST_TABLE + i * 8u + 4u, 0u));
    }
    assert(stronghold_guest_write32(
        &memory, TEST_TABLE + 7u * 8u, 0xDEADBEEFu));
    assert(stronghold_guest_write32(
        &memory, TEST_TABLE + 7u * 8u + 4u, 0xCAFEBABEu));

    run_case(&cpu, &memory, &dispatch, 0xDEADBEEFu, 0xCAFEBABEu, 7u);
    assert(cpu.cf == 0u && cpu.pf == 1u && cpu.af == 0u);
    assert(cpu.zf == 1u && cpu.sf == 0u && cpu.of == 0u);
    run_case(&cpu, &memory, &dispatch, 0x00000013u, 13u, 0u);
    assert(cpu.cf == 1u && cpu.pf == 0u && cpu.af == 1u);
    assert(cpu.zf == 0u && cpu.sf == 1u && cpu.of == 0u);
    run_case(&cpu, &memory, &dispatch, 0x00000024u, 13u, 0x11u);
    assert(cpu.cf == 0u && cpu.pf == 1u && cpu.af == 0u);
    assert(cpu.zf == 1u && cpu.sf == 0u && cpu.of == 0u);
    run_case(&cpu, &memory, &dispatch, 0x00000012u, 22u, 0x0Eu);
    assert(cpu.cf == 0u && cpu.pf == 0u && cpu.af == 1u);
    assert(cpu.zf == 0u && cpu.sf == 0u && cpu.of == 0u);
    run_case(&cpu, &memory, &dispatch, 0x00000025u, 22u, 0x0Eu);
    run_case(&cpu, &memory, &dispatch, 0x000000BBu, 22u, 0x0Eu);
    run_case(&cpu, &memory, &dispatch, 0x000000BCu, 8u, 0x0Eu);
    run_case(&cpu, &memory, &dispatch, 0x000000CAu, 8u, 0x0Eu);
    run_case(&cpu, &memory, &dispatch, 0x000000CBu, 22u, 0x0Eu);

    /* The table lies beyond this deliberately short guest-memory mapping.
     * The function must fault closed before popping its caller's return VA. */
    {
        static uint8_t small_arena[TEST_SMALL_IMAGE_SIZE];
        StrongholdGuestMemory small_memory;
        assert(stronghold_guest_memory_init(
            &small_memory, small_arena, TEST_IMAGE_BASE, sizeof(small_arena)));
        stronghold_x86_cpu_reset(&cpu);
        assert(stronghold_x86_cpu_bind_runtime(&cpu, &small_memory, &dispatch));
        assert(stronghold_guest_write32(&small_memory, TEST_STACK, TEST_RETURN));
        assert(stronghold_guest_write32(&small_memory, TEST_STACK + 4u, 0x13u));
        cpu.esp = TEST_STACK;
        cpu.eip = TEST_FUNCTION;
        assert(stronghold_recomp_step(&dispatch, &cpu) ==
               STRONGHOLD_RECOMP_DISPATCH_EXCEPTION);
        assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);
        assert(cpu.esp == TEST_STACK);
        assert(cpu.eip == TEST_FUNCTION);
    }

    /* The fallback PUSH 0x0D faults when ESP is at the guest mapping base. */
    assert(stronghold_guest_write32(&memory, TEST_IMAGE_BASE, TEST_RETURN));
    assert(stronghold_guest_write32(&memory, TEST_IMAGE_BASE + 4u, 0x13u));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.esp = TEST_IMAGE_BASE;
    cpu.eip = TEST_FUNCTION;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_EXCEPTION);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);
    assert(cpu.eax == 0x13u);
    assert(cpu.esp == TEST_IMAGE_BASE);
    assert(cpu.eip == TEST_FUNCTION);
    assert(cpu.dispatch_depth == 0u);

    puts("stronghold_hd_sub_53D6FC: PASS");
    return 0;
}
