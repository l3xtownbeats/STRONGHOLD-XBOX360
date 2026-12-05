#include "recomp_cpu.h"

#include <string.h>


static bool even_parity_u8(uint8_t value)
{
    unsigned ones = 0u;
    for (unsigned bit = 0u; bit < 8u; ++bit)
        ones += (unsigned)((value >> bit) & 1u);
    return (ones & 1u) == 0u;
}

static uint32_t arithmetic_szp(uint32_t result)
{
    uint32_t flags = 0u;
    if (result == 0u)
        flags |= STRONGHOLD_X86_ZF;
    if ((result & 0x80000000u) != 0u)
        flags |= STRONGHOLD_X86_SF;
    if (even_parity_u8((uint8_t)result))
        flags |= STRONGHOLD_X86_PF;
    return flags;
}

static void update_arithmetic_flags(StrongholdX86CpuState *cpu,
                                    uint32_t mask, uint32_t values)
{
    if (cpu == NULL)
        return;
    cpu->eflags = (cpu->eflags & ~mask) | (values & mask) |
                  STRONGHOLD_X86_FIXED;
}

uint32_t stronghold_x86_add32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right)
{
    const uint64_t wide = (uint64_t)left + (uint64_t)right;
    const uint32_t result = (uint32_t)wide;
    uint32_t flags = arithmetic_szp(result);
    if ((wide >> 32) != 0u)
        flags |= STRONGHOLD_X86_CF;
    if (((left ^ right ^ result) & 0x10u) != 0u)
        flags |= STRONGHOLD_X86_AF;
    if (((~(left ^ right) & (left ^ result)) & 0x80000000u) != 0u)
        flags |= STRONGHOLD_X86_OF;
    update_arithmetic_flags(cpu,
        STRONGHOLD_X86_CF | STRONGHOLD_X86_PF | STRONGHOLD_X86_AF |
        STRONGHOLD_X86_ZF | STRONGHOLD_X86_SF | STRONGHOLD_X86_OF,
        flags);
    return result;
}

uint32_t stronghold_x86_sub32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right)
{
    const uint32_t result = left - right;
    uint32_t flags = arithmetic_szp(result);
    if (left < right)
        flags |= STRONGHOLD_X86_CF;
    if (((left ^ right ^ result) & 0x10u) != 0u)
        flags |= STRONGHOLD_X86_AF;
    if ((((left ^ right) & (left ^ result)) & 0x80000000u) != 0u)
        flags |= STRONGHOLD_X86_OF;
    update_arithmetic_flags(cpu,
        STRONGHOLD_X86_CF | STRONGHOLD_X86_PF | STRONGHOLD_X86_AF |
        STRONGHOLD_X86_ZF | STRONGHOLD_X86_SF | STRONGHOLD_X86_OF,
        flags);
    return result;
}

uint32_t stronghold_x86_logic32(StrongholdX86CpuState *cpu, uint32_t result)
{
    update_arithmetic_flags(cpu,
        STRONGHOLD_X86_CF | STRONGHOLD_X86_PF | STRONGHOLD_X86_ZF |
        STRONGHOLD_X86_SF | STRONGHOLD_X86_OF,
        arithmetic_szp(result));
    return result;
}

uint32_t stronghold_x86_inc32(StrongholdX86CpuState *cpu, uint32_t value)
{
    const uint32_t carry = cpu != NULL ? cpu->eflags & STRONGHOLD_X86_CF : 0u;
    const uint32_t result = stronghold_x86_add32(cpu, value, 1u);
    if (cpu != NULL)
        update_arithmetic_flags(cpu, STRONGHOLD_X86_CF, carry);
    return result;
}

uint32_t stronghold_x86_dec32(StrongholdX86CpuState *cpu, uint32_t value)
{
    const uint32_t carry = cpu != NULL ? cpu->eflags & STRONGHOLD_X86_CF : 0u;
    const uint32_t result = stronghold_x86_sub32(cpu, value, 1u);
    if (cpu != NULL)
        update_arithmetic_flags(cpu, STRONGHOLD_X86_CF, carry);
    return result;
}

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

    if (cpu == NULL || (unsigned)condition > (unsigned)STRONGHOLD_X86_CC_G) {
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
