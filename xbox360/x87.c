#include "x87.h"

#include "guest_memory.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

enum {
    X87_STATUS_IE = 1u << 0,
    X87_STATUS_SF = 1u << 6,
    X87_STATUS_C1 = 1u << 9,
    X87_STATUS_TOP_MASK = 7u << 11,
    X87_CONTROL_ROUND_MASK = 3u << 10,
    X87_EXP_BIAS = 16383,
    X87_EXP_SPECIAL = 0x7FFF
};

enum {
    X87_RC_NEAREST = 0,
    X87_RC_DOWN = 1,
    X87_RC_UP = 2,
    X87_RC_ZERO = 3
};

typedef struct {
    uint64_t significand;
    uint16_t sign_exponent;
} X87Ext80;

static bool guest_fault(StrongholdX86CpuState *cpu)
{
    if (cpu != NULL)
        cpu->exception_code = UINT32_C(0xC0000005);
    return false;
}

static uint16_t x87_exp(const X87Ext80 *value)
{
    return (uint16_t)(value->sign_exponent & UINT16_C(0x7FFF));
}

static bool x87_negative(const X87Ext80 *value)
{
    return (value->sign_exponent & UINT16_C(0x8000)) != 0u;
}

static X87Ext80 x87_read_slot(const StrongholdX86CpuState *cpu, uint32_t slot)
{
    X87Ext80 value = {0u, 0u};
    const uint8_t *raw = cpu->x87_raw[slot & 7u];
    for (unsigned i = 0u; i < 8u; ++i)
        value.significand |= (uint64_t)raw[i] << (i * 8u);
    value.sign_exponent = (uint16_t)(
        (uint16_t)raw[8] | ((uint16_t)raw[9] << 8));
    return value;
}

static void x87_write_slot(
    StrongholdX86CpuState *cpu, uint32_t slot, const X87Ext80 *value)
{
    uint8_t *raw = cpu->x87_raw[slot & 7u];
    for (unsigned i = 0u; i < 8u; ++i)
        raw[i] = (uint8_t)(value->significand >> (i * 8u));
    raw[8] = (uint8_t)value->sign_exponent;
    raw[9] = (uint8_t)(value->sign_exponent >> 8);
}

static uint32_t x87_physical(const StrongholdX86CpuState *cpu, uint32_t index)
{
    return ((uint32_t)cpu->x87_top + index) & 7u;
}

static void x87_sync_top(StrongholdX86CpuState *cpu)
{
    cpu->x87_top &= 7u;
    cpu->fpu_top = (int)cpu->x87_top;
    cpu->fpu_sw = (cpu->fpu_sw & ~X87_STATUS_TOP_MASK) |
        ((uint32_t)cpu->x87_top << 11);
}

static void x87_stack_fault(StrongholdX86CpuState *cpu, bool overflow)
{
    cpu->fpu_sw |= X87_STATUS_IE | X87_STATUS_SF;
    if (overflow)
        cpu->fpu_sw |= X87_STATUS_C1;
    else
        cpu->fpu_sw &= ~X87_STATUS_C1;
    x87_sync_top(cpu);
}

static bool x87_push_raw(
    StrongholdX86CpuState *cpu, const uint8_t raw[10])
{
    if (cpu == NULL || raw == NULL)
        return false;
    if (cpu->x87_valid == UINT8_MAX) {
        x87_stack_fault(cpu, true);
        return false;
    }
    const uint32_t next = ((uint32_t)cpu->x87_top + 7u) & 7u;
    const uint8_t bit = (uint8_t)(1u << next);
    if ((cpu->x87_valid & bit) != 0u) {
        x87_stack_fault(cpu, true);
        return false;
    }
    cpu->x87_top = (uint8_t)next;
    memcpy(cpu->x87_raw[next], raw, 10u);
    cpu->x87_valid |= bit;
    x87_sync_top(cpu);
    return true;
}

static bool x87_push_value(
    StrongholdX86CpuState *cpu, const X87Ext80 *value)
{
    uint8_t raw[10];
    for (unsigned i = 0u; i < 8u; ++i)
        raw[i] = (uint8_t)(value->significand >> (i * 8u));
    raw[8] = (uint8_t)value->sign_exponent;
    raw[9] = (uint8_t)(value->sign_exponent >> 8);
    return x87_push_raw(cpu, raw);
}

static bool x87_pop(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return false;
    const uint8_t bit = (uint8_t)(1u << cpu->x87_top);
    if ((cpu->x87_valid & bit) == 0u) {
        x87_stack_fault(cpu, false);
        return false;
    }
    cpu->x87_valid &= (uint8_t)~bit;
    memset(cpu->x87_raw[cpu->x87_top], 0, sizeof(cpu->x87_raw[0]));
    cpu->x87_top = (uint8_t)(((uint32_t)cpu->x87_top + 1u) & 7u);
    x87_sync_top(cpu);
    return true;
}

static bool x87_get_st(
    StrongholdX86CpuState *cpu, uint32_t index, X87Ext80 *value)
{
    if (cpu == NULL || value == NULL || index >= 8u)
        return false;
    const uint32_t physical = x87_physical(cpu, index);
    if ((cpu->x87_valid & (uint8_t)(1u << physical)) == 0u) {
        x87_stack_fault(cpu, false);
        return false;
    }
    *value = x87_read_slot(cpu, physical);
    return true;
}

static uint32_t x87_rounding_mode(const StrongholdX86CpuState *cpu)
{
    return (uint32_t)((cpu->x87_cw & X87_CONTROL_ROUND_MASK) >> 10);
}

static uint64_t x87_round_right(
    uint64_t value, unsigned shift, uint32_t mode, bool negative)
{
    uint64_t quotient;
    uint64_t remainder;
    bool round_up = false;

    if (shift == 0u)
        return value;
    if (shift > 64u) {
        quotient = 0u;
        remainder = value;
    } else if (shift == 64u) {
        quotient = 0u;
        remainder = value;
    } else {
        const uint64_t mask = (UINT64_C(1) << shift) - 1u;
        quotient = value >> shift;
        remainder = value & mask;
    }
    if (remainder == 0u)
        return quotient;

    switch (mode) {
    case X87_RC_NEAREST:
        if (shift <= 64u) {
            const uint64_t half = UINT64_C(1) << (shift - 1u);
            if (remainder > half ||
                (remainder == half && (quotient & 1u) != 0u))
                round_up = true;
        }
        break;
    case X87_RC_DOWN:
        round_up = negative;
        break;
    case X87_RC_UP:
        round_up = !negative;
        break;
    case X87_RC_ZERO:
    default:
        break;
    }
    return quotient + (round_up ? 1u : 0u);
}

static X87Ext80 x87_from_f32(uint32_t bits)
{
    const uint32_t sign = bits >> 31;
    const uint32_t exponent = (bits >> 23) & 0xFFu;
    const uint32_t fraction = bits & UINT32_C(0x007FFFFF);
    X87Ext80 value = {0u, (uint16_t)(sign << 15)};
    if (exponent == 0xFFu) {
        value.sign_exponent |= X87_EXP_SPECIAL;
        value.significand = UINT64_C(0x8000000000000000) |
            ((uint64_t)fraction << 40);
        return value;
    }
    if (exponent == 0u) {
        if (fraction == 0u)
            return value;
        unsigned top = 31u;
        while (((fraction >> top) & 1u) == 0u)
            --top;
        const int unbiased = (int)top - 149;
        value.significand = (uint64_t)fraction << (63u - top);
        value.sign_exponent |= (uint16_t)(unbiased + X87_EXP_BIAS);
        return value;
    }
    value.significand = UINT64_C(0x8000000000000000) |
        ((uint64_t)fraction << 40);
    value.sign_exponent |= (uint16_t)((int)exponent - 127 + X87_EXP_BIAS);
    return value;
}

static X87Ext80 x87_from_f64(uint64_t bits)
{
    const uint32_t sign = (uint32_t)(bits >> 63);
    const uint32_t exponent = (uint32_t)((bits >> 52) & 0x7FFu);
    const uint64_t fraction = bits & UINT64_C(0x000FFFFFFFFFFFFF);
    X87Ext80 value = {0u, (uint16_t)(sign << 15)};
    if (exponent == 0x7FFu) {
        value.sign_exponent |= X87_EXP_SPECIAL;
        value.significand = UINT64_C(0x8000000000000000) |
            (fraction << 11);
        return value;
    }
    if (exponent == 0u) {
        if (fraction == 0u)
            return value;
        unsigned top = 63u;
        while (((fraction >> top) & 1u) == 0u)
            --top;
        const int unbiased = (int)top - 1074;
        value.significand = fraction << (63u - top);
        value.sign_exponent |= (uint16_t)(unbiased + X87_EXP_BIAS);
        return value;
    }
    value.significand = UINT64_C(0x8000000000000000) |
        (fraction << 11);
    value.sign_exponent |= (uint16_t)((int)exponent - 1023 + X87_EXP_BIAS);
    return value;
}

static X87Ext80 x87_from_integer(uint64_t magnitude, bool negative)
{
    X87Ext80 value = {0u, (uint16_t)(negative ? 0x8000u : 0u)};
    if (magnitude == 0u)
        return value;
    unsigned top = 63u;
    while (((magnitude >> top) & 1u) == 0u)
        --top;
    value.significand = magnitude << (63u - top);
    value.sign_exponent |= (uint16_t)((int)top + X87_EXP_BIAS);
    return value;
}

static uint64_t x87_to_ieee(
    const X87Ext80 *value, unsigned precision, int exponent_bits,
    int exponent_bias, uint32_t rounding_mode)
{
    const uint64_t sign_bit = x87_negative(value) ? 1u : 0u;
    const unsigned fraction_bits = precision - 1u;
    const uint64_t fraction_mask = (UINT64_C(1) << fraction_bits) - 1u;
    const uint64_t sign_shift = fraction_bits + (unsigned)exponent_bits;
    const uint64_t sign = sign_bit << sign_shift;
    const uint16_t raw_exp = x87_exp(value);
    const uint64_t int_bit = UINT64_C(0x8000000000000000);
    const uint64_t max_ieee_exp =
        (UINT64_C(1) << (unsigned)exponent_bits) - 1u;
    const int min_unbiased = 1 - exponent_bias;
    const int max_unbiased = (int)max_ieee_exp - 2 - exponent_bias;

    if (raw_exp == X87_EXP_SPECIAL) {
        if (value->significand == int_bit)
            return sign | (max_ieee_exp << fraction_bits);
        uint64_t payload = (value->significand >> (64u - precision)) &
            fraction_mask;
        if (payload == 0u)
            payload = UINT64_C(1) << (fraction_bits - 1u);
        return sign | (max_ieee_exp << fraction_bits) | payload;
    }
    if (raw_exp == 0u && value->significand == 0u)
        return sign;

    uint64_t significand = value->significand;
    int unbiased = raw_exp == 0u
        ? 1 - X87_EXP_BIAS
        : (int)raw_exp - X87_EXP_BIAS;
    if ((significand & int_bit) == 0u) {
        if (raw_exp != 0u)
            return sign | (max_ieee_exp << fraction_bits) |
                (UINT64_C(1) << (fraction_bits - 1u));
        while (significand != 0u && (significand & int_bit) == 0u) {
            significand <<= 1;
            --unbiased;
        }
    }
    if (unbiased > max_unbiased) {
        const bool to_max_finite =
            rounding_mode == X87_RC_ZERO ||
            (rounding_mode == X87_RC_DOWN && sign_bit == 0u) ||
            (rounding_mode == X87_RC_UP && sign_bit != 0u);
        if (to_max_finite) {
            const uint64_t all_fraction = fraction_mask;
            return sign | ((max_ieee_exp - 1u) << fraction_bits) |
                all_fraction;
        }
        return sign | (max_ieee_exp << fraction_bits);
    }

    if (unbiased >= min_unbiased) {
        uint64_t rounded = x87_round_right(
            significand, 64u - precision, rounding_mode, sign_bit != 0u);
        if (rounded >= (UINT64_C(1) << precision)) {
            rounded >>= 1;
            ++unbiased;
        }
        if (unbiased > max_unbiased)
            return sign | (max_ieee_exp << fraction_bits);
        const uint64_t exp_field = (uint64_t)(unbiased + exponent_bias);
        return sign | (exp_field << fraction_bits) |
            (rounded & fraction_mask);
    }

    const int shift_signed =
        64 + min_unbiased - (int)precision - unbiased;
    const unsigned shift = shift_signed > 0
        ? (unsigned)shift_signed : 0u;
    const uint64_t rounded = x87_round_right(
        significand, shift, rounding_mode, sign_bit != 0u);
    if (rounded >= (UINT64_C(1) << fraction_bits))
        return sign | (UINT64_C(1) << fraction_bits);
    return sign | rounded;
}

static bool x87_to_integer(
    const X87Ext80 *value, unsigned width, uint32_t rounding_mode,
    uint64_t *bits_out)
{
    const uint16_t exponent = x87_exp(value);
    uint64_t magnitude;
    int unbiased;
    bool negative = x87_negative(value);
    uint64_t positive_limit;
    uint64_t negative_limit;

    if (bits_out == NULL || width == 0u || width > 64u)
        return false;
    positive_limit = width == 64u
        ? (uint64_t)INT64_MAX
        : (UINT64_C(1) << (width - 1u)) - 1u;
    negative_limit = UINT64_C(1) << (width - 1u);

    if (exponent == X87_EXP_SPECIAL) {
        *bits_out = negative_limit;
        return false;
    }
    if (exponent == 0u && value->significand == 0u) {
        *bits_out = 0u;
        return true;
    }

    magnitude = value->significand;
    unbiased = exponent == 0u
        ? 1 - X87_EXP_BIAS
        : (int)exponent - X87_EXP_BIAS;
    if ((magnitude & UINT64_C(0x8000000000000000)) == 0u) {
        if (exponent != 0u) {
            *bits_out = negative_limit;
            return false;
        }
        while (magnitude != 0u &&
               (magnitude & UINT64_C(0x8000000000000000)) == 0u) {
            magnitude <<= 1;
            --unbiased;
        }
    }

    if (unbiased > 63) {
        *bits_out = negative_limit;
        return false;
    }
    if (unbiased == 63) {
        if (!negative || magnitude != UINT64_C(0x8000000000000000)) {
            *bits_out = negative_limit;
            return false;
        }
        *bits_out = negative_limit;
        return width == 64u;
    }
    const unsigned shift = (unsigned)(63 - unbiased);
    const uint64_t rounded = x87_round_right(
        magnitude, shift, rounding_mode, negative);
    if ((!negative && rounded > positive_limit) ||
        (negative && rounded > negative_limit)) {
        *bits_out = negative_limit;
        return false;
    }
    *bits_out = negative ? (UINT64_C(0) - rounded) : rounded;
    return true;
}

static bool x87_read_memory(
    StrongholdX86CpuState *cpu, uint32_t address,
    void *destination, size_t size)
{
    if (cpu == NULL || cpu->memory == NULL || destination == NULL)
        return guest_fault(cpu);
    if (!stronghold_guest_read_bytes(
            (const StrongholdGuestMemory *)cpu->memory,
            address, destination, size))
        return guest_fault(cpu);
    return true;
}

static bool x87_write_memory(
    StrongholdX86CpuState *cpu, uint32_t address,
    const void *source, size_t size)
{
    if (cpu == NULL || cpu->memory == NULL || source == NULL)
        return guest_fault(cpu);
    if (!stronghold_guest_write_bytes(
            (StrongholdGuestMemory *)cpu->memory,
            address, source, size))
        return guest_fault(cpu);
    return true;
}

void stronghold_x87_reset(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return;
    memset(cpu->x87_raw, 0, sizeof(cpu->x87_raw));
    cpu->x87_valid = 0u;
    cpu->x87_top = 0u;
    cpu->x87_cw = UINT16_C(0x037F);
    cpu->fpu_sw = 0u;
    cpu->fpu_top = 0;
    x87_sync_top(cpu);
}

bool stronghold_x87_fld_m32(StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    uint32_t bits;
    X87Ext80 value;
    if (cpu == NULL || cpu->memory == NULL ||
        !stronghold_guest_read32(
            (const StrongholdGuestMemory *)cpu->memory, guest_va, &bits))
        return guest_fault(cpu);
    value = x87_from_f32(bits);
    return x87_push_value(cpu, &value);
}

bool stronghold_x87_fld_m64(StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    uint64_t bits;
    X87Ext80 value;
    if (cpu == NULL || cpu->memory == NULL ||
        !stronghold_guest_read64(
            (const StrongholdGuestMemory *)cpu->memory, guest_va, &bits))
        return guest_fault(cpu);
    value = x87_from_f64(bits);
    return x87_push_value(cpu, &value);
}

bool stronghold_x87_fld_m80(StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    uint8_t raw[10];
    if (!x87_read_memory(cpu, guest_va, raw, sizeof(raw)))
        return false;
    return x87_push_raw(cpu, raw);
}

static bool x87_fild_width(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned width)
{
    uint64_t bits = 0u;
    bool negative;
    uint64_t magnitude;
    if (cpu == NULL || cpu->memory == NULL)
        return guest_fault(cpu);
    if (width == 16u) {
        uint16_t v;
        if (!stronghold_guest_read16(
                (const StrongholdGuestMemory *)cpu->memory, guest_va, &v))
            return guest_fault(cpu);
        bits = v;
    } else if (width == 32u) {
        uint32_t v;
        if (!stronghold_guest_read32(
                (const StrongholdGuestMemory *)cpu->memory, guest_va, &v))
            return guest_fault(cpu);
        bits = v;
    } else if (width == 64u) {
        if (!stronghold_guest_read64(
                (const StrongholdGuestMemory *)cpu->memory, guest_va, &bits))
            return guest_fault(cpu);
    } else {
        return false;
    }
    const uint64_t sign_mask = UINT64_C(1) << (width - 1u);
    const uint64_t width_mask = width == 64u
        ? UINT64_MAX : (UINT64_C(1) << width) - 1u;
    bits &= width_mask;
    negative = (bits & sign_mask) != 0u;
    magnitude = negative ? ((~bits + 1u) & width_mask) : bits;
    const X87Ext80 value = x87_from_integer(magnitude, negative);
    return x87_push_value(cpu, &value);
}

bool stronghold_x87_fild_m16(StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    return x87_fild_width(cpu, guest_va, 16u);
}

bool stronghold_x87_fild_m32(StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    return x87_fild_width(cpu, guest_va, 32u);
}

bool stronghold_x87_fild_m64(StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    return x87_fild_width(cpu, guest_va, 64u);
}

static bool x87_store_float(
    StrongholdX86CpuState *cpu, uint32_t guest_va,
    unsigned precision, bool pop)
{
    X87Ext80 value;
    if (!x87_get_st(cpu, 0u, &value))
        return false;
    if (precision == 32u) {
        const uint32_t bits = (uint32_t)x87_to_ieee(
            &value, 24u, 8, 127, x87_rounding_mode(cpu));
        if (!stronghold_guest_write32(
                (StrongholdGuestMemory *)cpu->memory, guest_va, bits))
            return guest_fault(cpu);
    } else if (precision == 64u) {
        const uint64_t bits = x87_to_ieee(
            &value, 53u, 11, 1023, x87_rounding_mode(cpu));
        if (!stronghold_guest_write64(
                (StrongholdGuestMemory *)cpu->memory, guest_va, bits))
            return guest_fault(cpu);
    } else if (precision == 80u) {
        uint8_t raw[10];
        for (unsigned i = 0u; i < 8u; ++i)
            raw[i] = (uint8_t)(value.significand >> (i * 8u));
        raw[8] = (uint8_t)value.sign_exponent;
        raw[9] = (uint8_t)(value.sign_exponent >> 8);
        if (!x87_write_memory(cpu, guest_va, raw, sizeof(raw)))
            return false;
    } else {
        return false;
    }
    if (pop)
        return x87_pop(cpu);
    return true;
}

bool stronghold_x87_fst_m32(
    StrongholdX86CpuState *cpu, uint32_t guest_va, bool pop)
{
    return x87_store_float(cpu, guest_va, 32u, pop);
}

bool stronghold_x87_fst_m64(
    StrongholdX86CpuState *cpu, uint32_t guest_va, bool pop)
{
    return x87_store_float(cpu, guest_va, 64u, pop);
}

bool stronghold_x87_fst_m80(
    StrongholdX86CpuState *cpu, uint32_t guest_va, bool pop)
{
    return x87_store_float(cpu, guest_va, 80u, pop);
}

static bool x87_fistp_width(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned width)
{
    X87Ext80 value;
    uint64_t result;
    bool valid;
    if (!x87_get_st(cpu, 0u, &value))
        return false;
    valid = x87_to_integer(
        &value, width, x87_rounding_mode(cpu), &result);
    if (!valid)
        cpu->fpu_sw |= X87_STATUS_IE;
    bool wrote;
    if (width == 16u)
        wrote = stronghold_guest_write16(
            (StrongholdGuestMemory *)cpu->memory,
            guest_va, (uint16_t)result);
    else if (width == 32u)
        wrote = stronghold_guest_write32(
            (StrongholdGuestMemory *)cpu->memory,
            guest_va, (uint32_t)result);
    else
        wrote = stronghold_guest_write64(
            (StrongholdGuestMemory *)cpu->memory, guest_va, result);
    if (!wrote)
        return guest_fault(cpu);
    return x87_pop(cpu);
}

bool stronghold_x87_fistp_m16(
    StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    return x87_fistp_width(cpu, guest_va, 16u);
}

bool stronghold_x87_fistp_m32(
    StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    return x87_fistp_width(cpu, guest_va, 32u);
}

bool stronghold_x87_fistp_m64(
    StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    return x87_fistp_width(cpu, guest_va, 64u);
}

bool stronghold_x87_fld_st(
    StrongholdX86CpuState *cpu, uint32_t index)
{
    X87Ext80 value;
    if (!x87_get_st(cpu, index, &value))
        return false;
    return x87_push_value(cpu, &value);
}

bool stronghold_x87_fst_st(
    StrongholdX86CpuState *cpu, uint32_t index, bool pop)
{
    X87Ext80 value;
    if (cpu == NULL || index >= 8u || !x87_get_st(cpu, 0u, &value))
        return false;
    const uint32_t destination = x87_physical(cpu, index);
    cpu->x87_valid |= (uint8_t)(1u << destination);
    x87_write_slot(cpu, destination, &value);
    if (pop)
        return x87_pop(cpu);
    return true;
}

bool stronghold_x87_fxch(StrongholdX86CpuState *cpu, uint32_t index)
{
    X87Ext80 left, right;
    if (cpu == NULL || index >= 8u ||
        !x87_get_st(cpu, 0u, &left) ||
        !x87_get_st(cpu, index, &right))
        return false;
    x87_write_slot(cpu, x87_physical(cpu, 0u), &right);
    x87_write_slot(cpu, x87_physical(cpu, index), &left);
    return true;
}

bool stronghold_x87_fchs(StrongholdX86CpuState *cpu)
{
    X87Ext80 value;
    if (!x87_get_st(cpu, 0u, &value))
        return false;
    value.sign_exponent ^= UINT16_C(0x8000);
    x87_write_slot(cpu, x87_physical(cpu, 0u), &value);
    return true;
}

bool stronghold_x87_fabs(StrongholdX86CpuState *cpu)
{
    X87Ext80 value;
    if (!x87_get_st(cpu, 0u, &value))
        return false;
    value.sign_exponent &= UINT16_C(0x7FFF);
    x87_write_slot(cpu, x87_physical(cpu, 0u), &value);
    return true;
}

bool stronghold_x87_fld1(StrongholdX86CpuState *cpu)
{
    const X87Ext80 value = {
        UINT64_C(0x8000000000000000), UINT16_C(0x3FFF)
    };
    return x87_push_value(cpu, &value);
}

bool stronghold_x87_fldz(StrongholdX86CpuState *cpu)
{
    const X87Ext80 value = {0u, 0u};
    return x87_push_value(cpu, &value);
}

bool stronghold_x87_fldcw(StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    uint16_t control;
    if (cpu == NULL || cpu->memory == NULL ||
        !stronghold_guest_read16(
            (const StrongholdGuestMemory *)cpu->memory, guest_va, &control))
        return guest_fault(cpu);
    cpu->x87_cw = control;
    return true;
}

bool stronghold_x87_fnstcw(StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    if (cpu == NULL || cpu->memory == NULL ||
        !stronghold_guest_write16(
            (StrongholdGuestMemory *)cpu->memory, guest_va, cpu->x87_cw))
        return guest_fault(cpu);
    return true;
}

uint16_t stronghold_x87_status_word(const StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return 0u;
    return (uint16_t)((cpu->fpu_sw & ~X87_STATUS_TOP_MASK) |
        (((uint32_t)cpu->x87_top & 7u) << 11));
}

uint16_t stronghold_x87_control_word(const StrongholdX86CpuState *cpu)
{
    return cpu != NULL ? cpu->x87_cw : 0u;
}

uint16_t stronghold_x87_fnstsw_ax(StrongholdX86CpuState *cpu)
{
    return stronghold_x87_status_word(cpu);
}

bool stronghold_x87_fnstsw(StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    const uint16_t status = stronghold_x87_status_word(cpu);
    if (cpu == NULL || cpu->memory == NULL ||
        !stronghold_guest_write16(
            (StrongholdGuestMemory *)cpu->memory, guest_va, status))
        return guest_fault(cpu);
    return true;
}



/* 
 * Arithmetic/transcendental compatibility layer.
 *
 * The guest register file retains the raw 80-bit payload, but Xenon builds do
 * not expose an x87 execution unit. These helpers therefore convert through
 * IEEE-754 binary32, perform a bounded scalar operation, and write the result
 * back to raw-80. This deliberately favors a portable, contract-safe runtime
 * representation over host floating-point ABI leakage.
 */
typedef float StrongholdX87CompatScalar;

static StrongholdX87CompatScalar x87_to_float_compat(const X87Ext80 *value)
{
    const uint32_t bits = (uint32_t)x87_to_ieee(
        value, 24u, 8, 127, X87_RC_NEAREST);
    union { uint32_t u; float f; } cvt;
    cvt.u = bits;
    return cvt.f;
}

static X87Ext80 x87_from_float_compat(StrongholdX87CompatScalar value)
{
    union { uint32_t u; float f; } cvt;
    cvt.f = value;
    return x87_from_f32(cvt.u);
}

static StrongholdX87CompatScalar x87_apply_binary(
    StrongholdX87CompatScalar left,
    StrongholdX87CompatScalar right,
    unsigned op)
{
    switch (op) {
    case STRONGHOLD_X87_OP_ADD: return left + right;
    case STRONGHOLD_X87_OP_SUB: return left - right;
    case STRONGHOLD_X87_OP_SUBR: return right - left;
    case STRONGHOLD_X87_OP_MUL: return left * right;
    case STRONGHOLD_X87_OP_DIV: return left / right;
    case STRONGHOLD_X87_OP_DIVR: return right / left;
    default: return left;
    }
}

static StrongholdX87CompatScalar x87_abs_compat(
    StrongholdX87CompatScalar x)
{
    return x < 0.0f ? -x : x;
}

static StrongholdX87CompatScalar x87_sqrt_compat(
    StrongholdX87CompatScalar x)
{
    if (x != x || x == 0.0f)
        return x;
    if (x < 0.0f)
        return 0.0f / 0.0f;

    union { uint32_t u; float f; } seed;
    seed.f = x;
    uint32_t exponent = (seed.u >> 23) & UINT32_C(0xFF);
    if (exponent == 0u) {
        while (x < 1.0f) {
            x *= 4.0f;
            --exponent;
        }
    }
    const int e = (int)exponent - 127;
    int ge = e / 2;
    if (e < 0 && (e & 1))
        --ge;
    seed.u = (uint32_t)(ge + 127) << 23;
    StrongholdX87CompatScalar g = seed.f;
    if (e & 1)
        g *= 1.41421356f;
    for (unsigned i = 0u; i < 8u; ++i)
        g = 0.5f * (g + x / g);
    return g;
}

static StrongholdX87CompatScalar x87_reduce_angle(
    StrongholdX87CompatScalar x)
{
    static const StrongholdX87CompatScalar two_pi = 6.28318530718f;
    if (x != x || x == 0.0f)
        return x;
    if (x87_abs_compat(x) <= two_pi)
        return x;
    const StrongholdX87CompatScalar turns = x / two_pi;
    const int32_t k = (int32_t)turns;
    return x - (StrongholdX87CompatScalar)k * two_pi;
}

static StrongholdX87CompatScalar x87_sin_compat(
    StrongholdX87CompatScalar x)
{
    static const StrongholdX87CompatScalar pi = 3.14159265359f;
    static const StrongholdX87CompatScalar two_pi = 6.28318530718f;
    x = x87_reduce_angle(x);
    if (x > pi) x -= two_pi;
    if (x < -pi) x += two_pi;
    const StrongholdX87CompatScalar x2 = x * x;
    return x * (1.0f + x2 * (-1.0f / 6.0f +
        x2 * (1.0f / 120.0f +
        x2 * (-1.0f / 5040.0f +
        x2 * (1.0f / 362880.0f)))));
}

static StrongholdX87CompatScalar x87_cos_compat(
    StrongholdX87CompatScalar x)
{
    static const StrongholdX87CompatScalar half_pi = 1.57079632679f;
    return x87_sin_compat(x + half_pi);
}

static StrongholdX87CompatScalar x87_atan_compat(
    StrongholdX87CompatScalar x)
{
    static const StrongholdX87CompatScalar pi_over_4 = 0.78539816339f;
    static const StrongholdX87CompatScalar pi_over_2 = 1.57079632679f;
    const StrongholdX87CompatScalar ax = x87_abs_compat(x);
    if (ax <= 1.0f)
        return x * (pi_over_4 + 0.273f * (1.0f - ax));
    const StrongholdX87CompatScalar inv = 1.0f / x;
    const StrongholdX87CompatScalar base = pi_over_2 - x87_atan_compat(inv);
    return x < 0.0f ? base - pi_over_2 - pi_over_2 : base;
}

static StrongholdX87CompatScalar x87_atan2_compat(
    StrongholdX87CompatScalar y,
    StrongholdX87CompatScalar x)
{
    static const StrongholdX87CompatScalar pi = 3.14159265359f;
    static const StrongholdX87CompatScalar half_pi = 1.57079632679f;
    if (x > 0.0f) return x87_atan_compat(y / x);
    if (x < 0.0f && y >= 0.0f) return x87_atan_compat(y / x) + pi;
    if (x < 0.0f && y < 0.0f) return x87_atan_compat(y / x) - pi;
    if (x == 0.0f && y > 0.0f) return half_pi;
    if (x == 0.0f && y < 0.0f) return -half_pi;
    return 0.0f;
}

static StrongholdX87CompatScalar x87_remainder_compat(
    StrongholdX87CompatScalar a,
    StrongholdX87CompatScalar b)
{
    if (b == 0.0f || a != a || b != b)
        return 0.0f / 0.0f;
    const StrongholdX87CompatScalar q = a / b;
    if (x87_abs_compat(q) >= 16777216.0f)
        return 0.0f;
    int32_t n = (int32_t)q;
    const StrongholdX87CompatScalar frac =
        q - (StrongholdX87CompatScalar)n;
    if (frac > 0.5f || (frac == 0.5f && (n & 1) != 0))
        ++n;
    else if (frac < -0.5f || (frac == -0.5f && (n & 1) != 0))
        --n;
    return a - (StrongholdX87CompatScalar)n * b;
}

static bool x87_replace_st0(
    StrongholdX86CpuState *cpu, StrongholdX87CompatScalar value)
{
    if (cpu == NULL)
        return false;
    const X87Ext80 converted = x87_from_float_compat(value);
    x87_write_slot(cpu, x87_physical(cpu, 0u), &converted);
    return true;
}

bool stronghold_x87_arith_st(
    StrongholdX86CpuState *cpu, uint32_t dest_index, uint32_t src_index,
    unsigned op, bool pop)
{
    X87Ext80 dest, src;
    if (cpu == NULL || dest_index >= 8u || src_index >= 8u ||
        !x87_get_st(cpu, dest_index, &dest) ||
        !x87_get_st(cpu, src_index, &src))
        return false;
    const StrongholdX87CompatScalar a = x87_to_float_compat(&dest);
    const StrongholdX87CompatScalar b = x87_to_float_compat(&src);
    const StrongholdX87CompatScalar result = x87_apply_binary(a, b, op);
    const X87Ext80 converted = x87_from_float_compat(result);
    x87_write_slot(cpu, x87_physical(cpu, dest_index), &converted);
    if (pop)
        return x87_pop(cpu);
    return true;
}

static bool x87_arith_mem(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned op, unsigned bits)
{
    X87Ext80 left;
    if (cpu == NULL || !x87_get_st(cpu, 0u, &left))
        return false;
    const StrongholdX87CompatScalar a = x87_to_float_compat(&left);
    StrongholdX87CompatScalar b;
    if (bits == 32u) {
        uint32_t raw = 0u;
        if (!stronghold_guest_read32(
                (const StrongholdGuestMemory *)cpu->memory, guest_va, &raw))
            return guest_fault(cpu);
        union { uint32_t u; float f; } cvt;
        cvt.u = raw;
        b = cvt.f;
    } else {
        uint64_t raw = 0u;
        if (!stronghold_guest_read64(
                (const StrongholdGuestMemory *)cpu->memory, guest_va, &raw))
            return guest_fault(cpu);
        const X87Ext80 value = x87_from_f64(raw);
        b = x87_to_float_compat(&value);
    }
    return x87_replace_st0(cpu, x87_apply_binary(a, b, op));
}

bool stronghold_x87_arith_m32(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned op)
{
    return x87_arith_mem(cpu, guest_va, op, 32u);
}

bool stronghold_x87_arith_m64(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned op)
{
    return x87_arith_mem(cpu, guest_va, op, 64u);
}

static bool x87_fiarith_mem32(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned op)
{
    X87Ext80 left;
    uint32_t raw;
    int32_t signed_value;
    if (cpu == NULL || !x87_get_st(cpu, 0u, &left))
        return false;
    if (!stronghold_guest_read32(
            (const StrongholdGuestMemory *)cpu->memory, guest_va, &raw))
        return guest_fault(cpu);
    signed_value = (int32_t)raw;
    const bool negative = signed_value < 0;
    const uint32_t magnitude = negative
        ? (uint32_t)(-(int64_t)signed_value)
        : (uint32_t)signed_value;
    const X87Ext80 integer_value = x87_from_integer(magnitude, negative);
    const StrongholdX87CompatScalar a = x87_to_float_compat(&left);
    const StrongholdX87CompatScalar b = x87_to_float_compat(&integer_value);
    return x87_replace_st0(cpu, x87_apply_binary(a, b, op));
}

bool stronghold_x87_fiarith_m32(
    StrongholdX86CpuState *cpu, uint32_t guest_va, unsigned op)
{
    return x87_fiarith_mem32(cpu, guest_va, op);
}

bool stronghold_x87_fimul_m32(
    StrongholdX86CpuState *cpu, uint32_t guest_va)
{
    X87Ext80 value;
    uint32_t raw = 0u;
    if (cpu == NULL || cpu->memory == NULL ||
        !x87_get_st(cpu, 0u, &value) ||
        !stronghold_guest_read32(cpu->memory, guest_va, &raw))
        return false;
    const int32_t integer_value = (int32_t)raw;
    const StrongholdX87CompatScalar a = x87_to_float_compat(&value);
    const StrongholdX87CompatScalar b = (StrongholdX87CompatScalar)integer_value;
    return x87_replace_st0(cpu, x87_apply_binary(
        a, b, STRONGHOLD_X87_OP_MUL));
}

bool stronghold_x87_fsqrt(StrongholdX86CpuState *cpu)
{
    X87Ext80 value;
    if (!x87_get_st(cpu, 0u, &value))
        return false;
    return x87_replace_st0(cpu, x87_sqrt_compat(x87_to_float_compat(&value)));
}

bool stronghold_x87_fsin(StrongholdX86CpuState *cpu)
{
    X87Ext80 value;
    if (!x87_get_st(cpu, 0u, &value))
        return false;
    return x87_replace_st0(cpu, x87_sin_compat(x87_to_float_compat(&value)));
}

bool stronghold_x87_fcos(StrongholdX86CpuState *cpu)
{
    X87Ext80 value;
    if (!x87_get_st(cpu, 0u, &value))
        return false;
    return x87_replace_st0(cpu, x87_cos_compat(x87_to_float_compat(&value)));
}

bool stronghold_x87_fptan(StrongholdX86CpuState *cpu)
{
    X87Ext80 value;
    if (!x87_get_st(cpu, 0u, &value))
        return false;
    const StrongholdX87CompatScalar x = x87_to_float_compat(&value);
    const StrongholdX87CompatScalar tan_value =
        x87_sin_compat(x) / x87_cos_compat(x);
    if (!x87_replace_st0(cpu, tan_value))
        return false;
    const X87Ext80 one = { UINT64_C(0x8000000000000000), UINT16_C(0x3FFF) };
    return x87_push_value(cpu, &one);
}

bool stronghold_x87_fpatan(StrongholdX86CpuState *cpu)
{
    X87Ext80 st0, st1;
    if (cpu == NULL || !x87_get_st(cpu, 0u, &st0) || !x87_get_st(cpu, 1u, &st1))
        return false;
    const StrongholdX87CompatScalar y = x87_to_float_compat(&st0);
    const StrongholdX87CompatScalar x = x87_to_float_compat(&st1);
    if (!x87_replace_st0(cpu, x87_atan2_compat(y, x)))
        return false;
    X87Ext80 result;
    if (!x87_get_st(cpu, 0u, &result))
        return false;
    x87_write_slot(cpu, x87_physical(cpu, 1u), &result);
    return x87_pop(cpu);
}

bool stronghold_x87_fprem1(StrongholdX86CpuState *cpu)
{
    X87Ext80 st0, st1;
    if (cpu == NULL || !x87_get_st(cpu, 0u, &st0) || !x87_get_st(cpu, 1u, &st1))
        return false;
    const StrongholdX87CompatScalar a = x87_to_float_compat(&st0);
    const StrongholdX87CompatScalar b = x87_to_float_compat(&st1);
    return x87_replace_st0(cpu, x87_remainder_compat(a, b));
}


/* x87 unordered/ordered compare status bits. */
enum {
    X87_STATUS_C0 = 1u << 8,
    X87_STATUS_C2 = 1u << 10,
    X87_STATUS_C3 = 1u << 14,
    X87_STATUS_COMPARE_MASK = (1u << 8) | (1u << 10) | (1u << 14),
    X87_STATUS_EXCEPTION_CLEAR_MASK = 0x80FFu
};

static bool x87_is_nan(const X87Ext80 *value)
{
    return x87_exp(value) == X87_EXP_SPECIAL &&
        value->significand != UINT64_C(0x8000000000000000);
}

static bool x87_is_signaling_nan(const X87Ext80 *value)
{
    return x87_is_nan(value) &&
        (value->significand & UINT64_C(0x4000000000000000)) == 0u;
}

static bool x87_is_zero(const X87Ext80 *value)
{
    return x87_exp(value) == 0u && value->significand == 0u;
}

/* Returns -1, 0, +1, or 2 for unordered. */
static int x87_compare_values(const X87Ext80 *left, const X87Ext80 *right)
{
    int magnitude_order;
    const bool left_negative = x87_negative(left);
    const bool right_negative = x87_negative(right);

    if (x87_is_nan(left) || x87_is_nan(right))
        return 2;
    if (x87_is_zero(left) && x87_is_zero(right))
        return 0;
    if (left_negative != right_negative)
        return left_negative ? -1 : 1;

    if (x87_exp(left) < x87_exp(right))
        magnitude_order = -1;
    else if (x87_exp(left) > x87_exp(right))
        magnitude_order = 1;
    else if (left->significand < right->significand)
        magnitude_order = -1;
    else if (left->significand > right->significand)
        magnitude_order = 1;
    else
        magnitude_order = 0;

    return left_negative ? -magnitude_order : magnitude_order;
}

static bool x87_compare_and_pop(
    StrongholdX86CpuState *cpu, const X87Ext80 *left,
    const X87Ext80 *right, unsigned pop_count, bool quiet)
{
    const int order = x87_compare_values(left, right);
    cpu->fpu_sw &= ~X87_STATUS_COMPARE_MASK;
    if (order < 0)
        cpu->fpu_sw |= X87_STATUS_C0;
    else if (order == 0)
        cpu->fpu_sw |= X87_STATUS_C3;
    else if (order == 2)
        cpu->fpu_sw |= X87_STATUS_C0 | X87_STATUS_C2 | X87_STATUS_C3;

    if (order == 2 && (!quiet ||
        x87_is_signaling_nan(left) || x87_is_signaling_nan(right)))
        cpu->fpu_sw |= X87_STATUS_IE;

    for (unsigned i = 0u; i < pop_count; ++i) {
        if (!x87_pop(cpu))
            return false;
    }
    return true;
}

bool stronghold_x87_fcom_st(
    StrongholdX86CpuState *cpu, uint32_t index,
    unsigned pop_count, bool quiet)
{
    X87Ext80 left, right;
    if (cpu == NULL || pop_count > 2u ||
        !x87_get_st(cpu, 0u, &left) ||
        !x87_get_st(cpu, index, &right))
        return false;
    return x87_compare_and_pop(cpu, &left, &right, pop_count, quiet);
}

bool stronghold_x87_fcom_m32(
    StrongholdX86CpuState *cpu, uint32_t guest_va,
    unsigned pop_count, bool quiet)
{
    uint32_t bits;
    X87Ext80 left;
    if (cpu == NULL || pop_count > 2u ||
        !x87_get_st(cpu, 0u, &left))
        return false;
    if (!stronghold_guest_read32(
            (const StrongholdGuestMemory *)cpu->memory, guest_va, &bits))
        return guest_fault(cpu);
    const X87Ext80 right = x87_from_f32(bits);
    return x87_compare_and_pop(cpu, &left, &right, pop_count, quiet);
}

bool stronghold_x87_fcom_m64(
    StrongholdX86CpuState *cpu, uint32_t guest_va,
    unsigned pop_count, bool quiet)
{
    uint64_t bits;
    X87Ext80 left;
    if (cpu == NULL || pop_count > 2u ||
        !x87_get_st(cpu, 0u, &left))
        return false;
    if (!stronghold_guest_read64(
            (const StrongholdGuestMemory *)cpu->memory, guest_va, &bits))
        return guest_fault(cpu);
    const X87Ext80 right = x87_from_f64(bits);
    return x87_compare_and_pop(cpu, &left, &right, pop_count, quiet);
}

bool stronghold_x87_fcompp(StrongholdX86CpuState *cpu, bool quiet)
{
    return stronghold_x87_fcom_st(cpu, 1u, 2u, quiet);
}

void stronghold_x87_fnclex(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return;
    cpu->fpu_sw &= ~X87_STATUS_EXCEPTION_CLEAR_MASK;
    x87_sync_top(cpu);
}

bool stronghold_x87_fldpi(StrongholdX86CpuState *cpu)
{
    const X87Ext80 pi = {
        UINT64_C(0xC90FDAA22168C235), UINT16_C(0x4000)
    };
    return x87_push_value(cpu, &pi);
}
