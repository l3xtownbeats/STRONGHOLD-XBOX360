#include "recomp_cpu.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    StrongholdX86CpuState cpu;

    stronghold_x86_cpu_reset(&cpu);
    assert(cpu.eflags == STRONGHOLD_X86_FIXED);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.x87_top == 0u);

    cpu.eflags = STRONGHOLD_X86_FIXED | STRONGHOLD_X86_CF |
                 STRONGHOLD_X86_ZF | STRONGHOLD_X86_SF |
                 STRONGHOLD_X86_PF | STRONGHOLD_X86_OF;
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_O));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_NO));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_B));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_AE));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_E));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_NE));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_BE));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_A));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_S));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_NS));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_P));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_NP));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_L));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_GE));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_LE));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_G));
    assert(!stronghold_x86_condition(&cpu, (StrongholdX86Condition)99));
    assert(!stronghold_x86_condition(NULL, STRONGHOLD_X86_CC_E));

    cpu.eflags = STRONGHOLD_X86_FIXED;
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_A));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_GE));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_G));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_BE));
    stronghold_x86_cpu_reset(NULL);

    puts("recomp_cpu: PASS");
    return 0;
}
