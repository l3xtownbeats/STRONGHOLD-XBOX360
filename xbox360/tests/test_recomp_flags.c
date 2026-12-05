#include "recomp_cpu.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    StrongholdX86CpuState cpu;
    stronghold_x86_cpu_reset(&cpu);

    assert(stronghold_x86_add32(&cpu, 0x7FFFFFFFu, 1u) == 0x80000000u);
    assert((cpu.eflags & STRONGHOLD_X86_OF) != 0u);
    assert((cpu.eflags & STRONGHOLD_X86_SF) != 0u);
    assert((cpu.eflags & STRONGHOLD_X86_CF) == 0u);

    assert(stronghold_x86_add32(&cpu, 0xFFFFFFFFu, 1u) == 0u);
    assert((cpu.eflags & STRONGHOLD_X86_CF) != 0u);
    assert((cpu.eflags & STRONGHOLD_X86_ZF) != 0u);
    assert((cpu.eflags & STRONGHOLD_X86_PF) != 0u);

    assert(stronghold_x86_sub32(&cpu, 0u, 1u) == 0xFFFFFFFFu);
    assert((cpu.eflags & STRONGHOLD_X86_CF) != 0u);
    assert((cpu.eflags & STRONGHOLD_X86_SF) != 0u);
    assert((cpu.eflags & STRONGHOLD_X86_OF) == 0u);

    assert(stronghold_x86_sub32(&cpu, 0x80000000u, 1u) == 0x7FFFFFFFu);
    assert((cpu.eflags & STRONGHOLD_X86_OF) != 0u);

    assert(stronghold_x86_add32(&cpu, 0x0Fu, 1u) == 0x10u);
    assert((cpu.eflags & STRONGHOLD_X86_AF) != 0u);
    assert(stronghold_x86_sub32(&cpu, 0x10u, 1u) == 0x0Fu);
    assert((cpu.eflags & STRONGHOLD_X86_AF) != 0u);
    assert(stronghold_x86_logic32(&cpu, 2u) == 2u);
    assert((cpu.eflags & STRONGHOLD_X86_PF) == 0u);

    cpu.eflags = STRONGHOLD_X86_FIXED | STRONGHOLD_X86_AF |
                 STRONGHOLD_X86_CF | STRONGHOLD_X86_OF;
    assert(stronghold_x86_logic32(&cpu, 0u) == 0u);
    assert((cpu.eflags & STRONGHOLD_X86_AF) != 0u);
    assert((cpu.eflags & (STRONGHOLD_X86_CF | STRONGHOLD_X86_OF)) == 0u);
    assert((cpu.eflags & STRONGHOLD_X86_ZF) != 0u);

    stronghold_x86_eflags_unpack(&cpu, STRONGHOLD_X86_FIXED |
                 STRONGHOLD_X86_CF);
    assert(stronghold_x86_inc32(&cpu, 0xFFFFFFFFu) == 0u);
    assert((cpu.eflags & STRONGHOLD_X86_CF) != 0u);
    assert((cpu.eflags & STRONGHOLD_X86_ZF) != 0u);
    assert(stronghold_x86_dec32(&cpu, 0u) == 0xFFFFFFFFu);
    assert((cpu.eflags & STRONGHOLD_X86_CF) != 0u);
    assert((cpu.eflags & STRONGHOLD_X86_SF) != 0u);

    assert(stronghold_x86_add32(NULL, 1u, 2u) == 3u);
    assert(stronghold_x86_sub32(NULL, 1u, 2u) == 0xFFFFFFFFu);
    assert(stronghold_x86_inc32(NULL, 4u) == 5u);
    assert(stronghold_x86_dec32(NULL, 4u) == 3u);
    assert(stronghold_x86_logic32(NULL, 7u) == 7u);

    puts("recomp_flags: PASS");
    return 0;
}
