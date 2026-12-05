#include "recomp_dispatch.h"

#include <assert.h>
#include <stdio.h>

static void generated_entry_a(StrongholdX86CpuState *cpu)
{
    cpu->gpr[STRONGHOLD_X86_EAX] = 0x12345678u;
    cpu->eip = 0x00401005u;
}

static void generated_entry_b(StrongholdX86CpuState *cpu)
{
    cpu->gpr[STRONGHOLD_X86_EBX] ^= 0xFFu;
}

int main(void)
{
    StrongholdRecompDispatch dispatch;
    StrongholdRecompEntry storage[2];
    StrongholdX86CpuState cpu;

    assert(stronghold_recomp_dispatch_init(&dispatch, storage, 2u));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_bind(&dispatch, 0x00401000u,
                                  generated_entry_a) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(&dispatch, 0x00402000u,
                                  generated_entry_b) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(&dispatch, 0x00401000u,
                                  generated_entry_b) ==
           STRONGHOLD_RECOMP_DISPATCH_DUPLICATE);
    assert(stronghold_recomp_bind(&dispatch, 0x00403000u,
                                  generated_entry_b) ==
           STRONGHOLD_RECOMP_DISPATCH_FULL);

    assert(stronghold_recomp_invoke(&dispatch, 0x00401000u, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    cpu.eip = 0x00402000u;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x12345678u);
    assert(cpu.eip == 0x00401005u);
    cpu.gpr[STRONGHOLD_X86_EBX] = 0xA5u;
    assert(stronghold_recomp_invoke(&dispatch, 0x00402000u, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.gpr[STRONGHOLD_X86_EBX] == 0x5Au);
    assert(stronghold_recomp_invoke(&dispatch, 0x00409999u, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND);
    assert(stronghold_recomp_invoke(&dispatch, 0x00401000u, NULL) ==
           STRONGHOLD_RECOMP_DISPATCH_INVALID);

    assert(stronghold_recomp_unbind(&dispatch, 0x00401000u) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_unbind(&dispatch, 0x00401000u) ==
           STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND);
    assert(stronghold_recomp_invoke(&dispatch, 0x00402000u, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(!stronghold_recomp_dispatch_init(NULL, storage, 2u));
    assert(!stronghold_recomp_dispatch_init(&dispatch, NULL, 1u));

    puts("recomp_dispatch: PASS");
    return 0;
}
