#include "recomp_flags.h"

static uint32_t even_parity_flag(uint32_t value)
{
    uint8_t byte = (uint8_t)value;
    byte ^= (uint8_t)(byte >> 4);
    byte &= 0x0Fu;
    return ((UINT16_C(0x9669) >> byte) & 1u) == 0u
        ? STRONGHOLD_X86_PF : 0u;
}

static uint32_t result_flags(uint32_t result)
{
    uint32_t flags = even_parity_flag(result);
    if (result == 0u)
        flags |= STRONGHOLD_X86_ZF;
    if ((result & 0x80000000u) != 0u)
        flags |= STRONGHOLD_X86_SF;
    return flags;
}

static void write_arithmetic_flags(StrongholdX86CpuState *cpu,
                                   uint32_t result,
                                   uint32_t carry,
                                   uint32_t auxiliary,
                                   uint32_t overflow)
{
    const uint32_t mask = STRONGHOLD_X86_CF | STRONGHOLD_X86_PF |
        STRONGHOLD_X86_AF | STRONGHOLD_X86_ZF |
        STRONGHOLD_X86_SF | STRONGHOLD_X86_OF;
    if (cpu == NULL)
        return;
    cpu->eflags = (cpu->eflags & ~mask) | STRONGHOLD_X86_FIXED |
        result_flags(result) | carry | auxiliary | overflow;
}

uint32_t stronghold_x86_add32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right)
{
    const uint64_t wide = (uint64_t)left + right;
    const uint32_t result = (uint32_t)wide;
    const uint32_t carry = wide > UINT32_MAX ? STRONGHOLD_X86_CF : 0u;
    const uint32_t auxiliary =
        ((left ^ right ^ result) & 0x10u) != 0u ? STRONGHOLD_X86_AF : 0u;
    const uint32_t overflow =
        ((~(left ^ right) & (left ^ result)) & 0x80000000u) != 0u
            ? STRONGHOLD_X86_OF : 0u;
    write_arithmetic_flags(cpu, result, carry, auxiliary, overflow);
    return result;
}

uint32_t stronghold_x86_sub32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right)
{
    const uint32_t result = left - right;
    const uint32_t carry = left < right ? STRONGHOLD_X86_CF : 0u;
    const uint32_t auxiliary =
        ((left ^ right ^ result) & 0x10u) != 0u ? STRONGHOLD_X86_AF : 0u;
    const uint32_t overflow =
        (((left ^ right) & (left ^ result)) & 0x80000000u) != 0u
            ? STRONGHOLD_X86_OF : 0u;
    write_arithmetic_flags(cpu, result, carry, auxiliary, overflow);
    return result;
}

uint32_t stronghold_x86_logic32(StrongholdX86CpuState *cpu,
                                uint32_t result)
{
    if (cpu != NULL) {
        const uint32_t preserved = cpu->eflags &
            ~(STRONGHOLD_X86_CF | STRONGHOLD_X86_PF |
              STRONGHOLD_X86_ZF | STRONGHOLD_X86_SF |
              STRONGHOLD_X86_OF);
        cpu->eflags = preserved | STRONGHOLD_X86_FIXED |
                      result_flags(result);
    }
    return result;
}

uint32_t stronghold_x86_inc32(StrongholdX86CpuState *cpu, uint32_t value)
{
    const uint32_t result = value + 1u;
    if (cpu == NULL)
        return result;
    const uint32_t old_carry = cpu->eflags & STRONGHOLD_X86_CF;
    (void)stronghold_x86_add32(cpu, value, 1u);
    cpu->eflags = (cpu->eflags & ~STRONGHOLD_X86_CF) | old_carry;
    return result;
}

uint32_t stronghold_x86_dec32(StrongholdX86CpuState *cpu, uint32_t value)
{
    const uint32_t result = value - 1u;
    if (cpu == NULL)
        return result;
    const uint32_t old_carry = cpu->eflags & STRONGHOLD_X86_CF;
    (void)stronghold_x86_sub32(cpu, value, 1u);
    cpu->eflags = (cpu->eflags & ~STRONGHOLD_X86_CF) | old_carry;
    return result;
}
