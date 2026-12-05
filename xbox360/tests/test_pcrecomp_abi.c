#include "recomp_pcrecomp_abi.h"

#include <assert.h>
#include <stdio.h>

static void lifted_callee(CPU *cpu)
{
    cpu->eax += 2u;
    cpu->esp += 4u; /* pcrecomp emits RET as guest stack adjustment + C return */
}

static void lifted_caller(CPU *cpu)
{
    cpu->eax = 1u;
    push32(cpu, 0x004000F0u);
    dispatch(cpu, 0x00400020u);
    cpu->eax += 1u;
}

static void lifted_memory(CPU *cpu)
{
    cpu->eax = rd32(cpu, cpu->ecx + 4u);
    cpu->eax += 5u;
    wr32(cpu, cpu->ecx + 4u, cpu->eax);
}

static void lifted_atomic(CPU *cpu)
{
    cpu->eax = atomic_xadd32(cpu, cpu->ecx, 3u);
}

static void lifted_todo(CPU *cpu)
{
    RECOMP_TODO(0x00400030u, "test unsupported instruction");
    cpu->eax = 0xFFFFFFFFu;
}

int main(void)
{
    uint8_t arena[256] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdRecompEntry entries[4];
    StrongholdRecompDispatch dispatch_table;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_dispatch_init(&dispatch_table, entries, 4u));
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch_table));
    assert(stronghold_recomp_bind(
        &dispatch_table, 0x00400010u, lifted_caller) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch_table, 0x00400020u, lifted_callee) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch_table, 0x00400030u, lifted_todo) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch_table, 0x00400040u, lifted_memory) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch_table, 0x00400050u, lifted_atomic) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    cpu.eip = 0x00400010u;
    cpu.esp = 0x00400080u;
    assert(stronghold_recomp_step(&dispatch_table, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 4u);
    assert(cpu.esp == 0x00400080u);
    assert(cpu.dispatch_depth == 0u);

    cpu.ecx = 0x004000A0u;
    wr32(&cpu, cpu.ecx + 4u, 0x1234u);
    cpu.eip = 0x00400040u;
    assert(stronghold_recomp_step(&dispatch_table, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 0x1239u);
    assert(rd32(&cpu, cpu.ecx + 4u) == 0x1239u);

    wr32(&cpu, cpu.ecx, 10u);
    cpu.eip = 0x00400050u;
    assert(stronghold_recomp_step(&dispatch_table, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 10u);
    assert(rd32(&cpu, cpu.ecx) == 13u);

    cpu.exception_code = 0u;
    cpu.eip = 0x00400030u;
    assert(stronghold_recomp_step(&dispatch_table, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_UNSUPPORTED);
    assert(cpu.eax == 10u);

    puts("pcrecomp_abi: PASS");
    return 0;
}
