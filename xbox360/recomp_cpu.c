#include "recomp_cpu.h"

#include <string.h>

void stronghold_x86_cpu_reset(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL) {
        return;
    }
    memset(cpu, 0, sizeof(*cpu));
    cpu->eflags = STRONGHOLD_X86_FIXED;
}

bool stronghold_x86_condition(const StrongholdX86CpuState *cpu,
                              StrongholdX86Condition condition)
{
    bool cf, pf, zf, sf, of;

    if (cpu == NULL || condition < STRONGHOLD_X86_CC_O ||
        condition > STRONGHOLD_X86_CC_G) {
        return false;
    }

    cf = (cpu->eflags & STRONGHOLD_X86_CF) != 0u;
    pf = (cpu->eflags & STRONGHOLD_X86_PF) != 0u;
    zf = (cpu->eflags & STRONGHOLD_X86_ZF) != 0u;
    sf = (cpu->eflags & STRONGHOLD_X86_SF) != 0u;
    of = (cpu->eflags & STRONGHOLD_X86_OF) != 0u;

    switch (condition) {
    case STRONGHOLD_X86_CC_O:  return of;
    case STRONGHOLD_X86_CC_NO: return !of;
    case STRONGHOLD_X86_CC_B:  return cf;
    case STRONGHOLD_X86_CC_AE: return !cf;
    case STRONGHOLD_X86_CC_E:  return zf;
    case STRONGHOLD_X86_CC_NE: return !zf;
    case STRONGHOLD_X86_CC_BE: return cf || zf;
    case STRONGHOLD_X86_CC_A:  return !cf && !zf;
    case STRONGHOLD_X86_CC_S:  return sf;
    case STRONGHOLD_X86_CC_NS: return !sf;
    case STRONGHOLD_X86_CC_P:  return pf;
    case STRONGHOLD_X86_CC_NP: return !pf;
    case STRONGHOLD_X86_CC_L:  return sf != of;
    case STRONGHOLD_X86_CC_GE: return sf == of;
    case STRONGHOLD_X86_CC_LE: return zf || (sf != of);
    case STRONGHOLD_X86_CC_G:  return !zf && (sf == of);
    default: return false;
    }
}
