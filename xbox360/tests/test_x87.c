#include "x87.h"
#include "guest_memory.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    GUEST_BASE = 0x00400000u,
    GUEST_SIZE = 0x1000u,
    FLOAT_IN_VA = 0x00400100u,
    FLOAT_OUT_VA = 0x00400120u,
    INT_IN_VA = 0x00400140u,
    INT_OUT_VA = 0x00400160u,
    EXT_IN_VA = 0x00400180u,
    EXT_OUT_VA = 0x004001A0u,
    CONTROL_VA = 0x004001C0u,
    STATUS_VA = 0x004001C2u
};

static void write32(StrongholdGuestMemory *memory, uint32_t va, uint32_t value)
{
    assert(stronghold_guest_write32(memory, va, value));
}

static uint32_t read32(StrongholdGuestMemory *memory, uint32_t va)
{
    uint32_t value = 0u;
    assert(stronghold_guest_read32(memory, va, &value));
    return value;
}

static void test_ieee_and_extended_round_trip(
    StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory)
{
    static const uint8_t one_point_five_ext[10] = {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0, 0xFF, 0x3F
    };
    uint8_t raw[10] = {0};

    write32(memory, FLOAT_IN_VA, UINT32_C(0x3FC00000)); /* 1.5f */
    assert(stronghold_x87_fld_m32(cpu, FLOAT_IN_VA));
    assert(cpu->x87_top == 7u && cpu->x87_valid == 0x80u);
    assert(memcmp(cpu->x87_raw[7], one_point_five_ext, 10u) == 0);
    assert(stronghold_x87_fst_m64(cpu, FLOAT_OUT_VA, true));
    {
        uint64_t value = 0u;
        assert(stronghold_guest_read64(memory, FLOAT_OUT_VA, &value));
        assert(value == UINT64_C(0x3FF8000000000000)); /* 1.5 */
    }
    assert(cpu->x87_valid == 0u && cpu->x87_top == 0u);

    assert(stronghold_guest_write_bytes(
        memory, EXT_IN_VA, one_point_five_ext, sizeof(one_point_five_ext)));
    assert(stronghold_x87_fld_m80(cpu, EXT_IN_VA));
    assert(stronghold_x87_fst_m80(cpu, EXT_OUT_VA, false));
    assert(stronghold_guest_read_bytes(memory, EXT_OUT_VA, raw, sizeof(raw)));
    assert(memcmp(raw, one_point_five_ext, sizeof(raw)) == 0);
    assert(stronghold_x87_fst_m32(cpu, FLOAT_OUT_VA, true));
    assert(read32(memory, FLOAT_OUT_VA) == UINT32_C(0x3FC00000));

    /* IEEE subnormals round-trip through the normalized 80-bit payload. */
    write32(memory, FLOAT_IN_VA, 1u);
    assert(stronghold_x87_fld_m32(cpu, FLOAT_IN_VA));
    assert(stronghold_x87_fst_m32(cpu, FLOAT_OUT_VA, true));
    assert(read32(memory, FLOAT_OUT_VA) == 1u);

    /* Negative zero must preserve its sign through FLD/FST. */
    write32(memory, FLOAT_IN_VA, UINT32_C(0x80000000));
    assert(stronghold_x87_fld_m32(cpu, FLOAT_IN_VA));
    assert(stronghold_x87_fst_m32(cpu, FLOAT_OUT_VA, true));
    assert(read32(memory, FLOAT_OUT_VA) == UINT32_C(0x80000000));
}

static void test_signed_integer_arithmetic(
    StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory)
{
    stronghold_x87_reset(cpu);
    write32(memory, FLOAT_IN_VA, UINT32_C(0x3FC00000)); /* 1.5f */
    assert(stronghold_x87_fld_m32(cpu, FLOAT_IN_VA));
    write32(memory, INT_IN_VA, UINT32_C(0xFFFFFFFE)); /* -2 */
    assert(stronghold_x87_fiarith_m32(cpu, INT_IN_VA, STRONGHOLD_X87_OP_MUL));
    assert(stronghold_x87_fst_m32(cpu, FLOAT_OUT_VA, true));
    assert(read32(memory, FLOAT_OUT_VA) == UINT32_C(0xC0400000)); /* -3.0f */

    stronghold_x87_reset(cpu);
    write32(memory, FLOAT_IN_VA, UINT32_C(0x40000000)); /* 2.0f */
    assert(stronghold_x87_fld_m32(cpu, FLOAT_IN_VA));
    write32(memory, INT_IN_VA, 3u);
    assert(stronghold_x87_fiarith_m32(cpu, INT_IN_VA, STRONGHOLD_X87_OP_MUL));
    assert(stronghold_x87_fst_m32(cpu, FLOAT_OUT_VA, true));
    assert(read32(memory, FLOAT_OUT_VA) == UINT32_C(0x40C00000)); /* 6.0f */

    stronghold_x87_reset(cpu);
    cpu->exception_code = 0u;
    /* FI arithmetic validates ST(0) before reading the guest DWORD. Keep a
     * valid operand so this probes the out-of-range guest-memory path. */
    assert(stronghold_x87_fld1(cpu));
    assert(!stronghold_x87_fiarith_m32(
        cpu, GUEST_BASE + GUEST_SIZE - 2u, STRONGHOLD_X87_OP_MUL));
    assert(cpu->exception_code == UINT32_C(0xC0000005));
}

static void test_integer_conversions(
    StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory)
{
    write32(memory, INT_IN_VA, UINT32_C(0xFFFFCFC7)); /* -12345 */
    assert(stronghold_x87_fild_m32(cpu, INT_IN_VA));
    assert(stronghold_x87_fistp_m32(cpu, INT_OUT_VA));
    assert(read32(memory, INT_OUT_VA) == UINT32_C(0xFFFFCFC7));

    /* The default x87 rounding mode is nearest-even: +/-2.5 -> +/-2. */
    assert(stronghold_guest_write64(
        memory, FLOAT_IN_VA, UINT64_C(0x4004000000000000))); /* +2.5 */
    assert(stronghold_x87_fld_m64(cpu, FLOAT_IN_VA));
    assert(stronghold_x87_fistp_m32(cpu, INT_OUT_VA));
    assert(read32(memory, INT_OUT_VA) == 2u);

    assert(stronghold_guest_write64(
        memory, FLOAT_IN_VA, UINT64_C(0xC004000000000000))); /* -2.5 */
    assert(stronghold_x87_fld_m64(cpu, FLOAT_IN_VA));
    assert(stronghold_x87_fistp_m32(cpu, INT_OUT_VA));
    assert(read32(memory, INT_OUT_VA) == UINT32_C(0xFFFFFFFE));

    /* Round up toward +infinity; the mode is encoded in CW bits 10..11. */
    assert(stronghold_guest_write16(memory, CONTROL_VA, UINT16_C(0x0B7F)));
    assert(stronghold_x87_fldcw(cpu, CONTROL_VA));
    assert(stronghold_x87_control_word(cpu) == UINT16_C(0x0B7F));
    assert(stronghold_guest_write64(
        memory, FLOAT_IN_VA, UINT64_C(0x4000CCCCCCCCCCCD))); /* +2.1 */
    assert(stronghold_x87_fld_m64(cpu, FLOAT_IN_VA));
    assert(stronghold_x87_fistp_m32(cpu, INT_OUT_VA));
    assert(read32(memory, INT_OUT_VA) == 3u);
    assert(stronghold_guest_write64(
        memory, FLOAT_IN_VA, UINT64_C(0xC000CCCCCCCCCCCD))); /* -2.1 */
    assert(stronghold_x87_fld_m64(cpu, FLOAT_IN_VA));
    assert(stronghold_x87_fistp_m32(cpu, INT_OUT_VA));
    assert(read32(memory, INT_OUT_VA) == UINT32_C(0xFFFFFFFE));

    /* Restore default CW and verify its guest-memory store. */
    assert(stronghold_guest_write16(memory, CONTROL_VA, UINT16_C(0x037F)));
    assert(stronghold_x87_fldcw(cpu, CONTROL_VA));
    assert(stronghold_x87_fnstcw(cpu, CONTROL_VA + 2u));
    {
        uint16_t control = 0u;
        assert(stronghold_guest_read16(memory, CONTROL_VA + 2u, &control));
        assert(control == UINT16_C(0x037F));
    }
}

static void test_signed_overflow_rounding(
    StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory)
{
    static const uint8_t positive_overflow[10] = {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x7F, 0x40
    };
    static const uint8_t negative_overflow[10] = {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x7F, 0xC0
    };

    /* RC=down: positive overflow saturates to the largest finite float. */
    assert(stronghold_guest_write16(memory, CONTROL_VA, UINT16_C(0x077F)));
    assert(stronghold_x87_fldcw(cpu, CONTROL_VA));
    assert(stronghold_guest_write_bytes(
        memory, EXT_IN_VA, positive_overflow, sizeof(positive_overflow)));
    assert(stronghold_x87_fld_m80(cpu, EXT_IN_VA));
    assert(stronghold_x87_fst_m32(cpu, FLOAT_OUT_VA, true));
    assert(read32(memory, FLOAT_OUT_VA) == UINT32_C(0x7F7FFFFF));

    /* RC=down: negative overflow rounds away from zero to -infinity. */
    assert(stronghold_guest_write_bytes(
        memory, EXT_IN_VA, negative_overflow, sizeof(negative_overflow)));
    assert(stronghold_x87_fld_m80(cpu, EXT_IN_VA));
    assert(stronghold_x87_fst_m32(cpu, FLOAT_OUT_VA, true));
    assert(read32(memory, FLOAT_OUT_VA) == UINT32_C(0xFF800000));

    /* RC=up: positive overflow goes to +infinity; negative saturates. */
    assert(stronghold_guest_write16(memory, CONTROL_VA, UINT16_C(0x0B7F)));
    assert(stronghold_x87_fldcw(cpu, CONTROL_VA));
    assert(stronghold_guest_write_bytes(
        memory, EXT_IN_VA, positive_overflow, sizeof(positive_overflow)));
    assert(stronghold_x87_fld_m80(cpu, EXT_IN_VA));
    assert(stronghold_x87_fst_m32(cpu, FLOAT_OUT_VA, true));
    assert(read32(memory, FLOAT_OUT_VA) == UINT32_C(0x7F800000));

    assert(stronghold_guest_write_bytes(
        memory, EXT_IN_VA, negative_overflow, sizeof(negative_overflow)));
    assert(stronghold_x87_fld_m80(cpu, EXT_IN_VA));
    assert(stronghold_x87_fst_m32(cpu, FLOAT_OUT_VA, true));
    assert(read32(memory, FLOAT_OUT_VA) == UINT32_C(0xFF7FFFFF));

    assert(stronghold_guest_write16(memory, CONTROL_VA, UINT16_C(0x037F)));
    assert(stronghold_x87_fldcw(cpu, CONTROL_VA));
}

static void test_stack_and_status(
    StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory)
{
    stronghold_x87_reset(cpu);
    assert(stronghold_x87_fld1(cpu));
    assert(stronghold_x87_fldz(cpu));
    assert(stronghold_x87_status_word(cpu) ==
           (uint16_t)(6u << 11));
    assert(stronghold_x87_fxch(cpu, 1u));
    assert(stronghold_x87_fst_st(cpu, 1u, false));
    assert(stronghold_x87_fnstsw(cpu, STATUS_VA));
    {
        uint16_t status = 0u;
        assert(stronghold_guest_read16(memory, STATUS_VA, &status));
        assert(status == stronghold_x87_status_word(cpu));
        assert(stronghold_x87_fnstsw_ax(cpu) == status);
    }
    assert(stronghold_x87_fst_m64(cpu, FLOAT_OUT_VA, true));
    {
        uint64_t value = 0u;
        assert(stronghold_guest_read64(memory, FLOAT_OUT_VA, &value));
        assert(value == UINT64_C(0x3FF0000000000000)); /* ST(0) = 1.0 */
    }

    stronghold_x87_reset(cpu);
    for (unsigned i = 0u; i < 8u; ++i)
        assert(stronghold_x87_fld1(cpu));
    assert(cpu->x87_valid == UINT8_MAX);
    assert(!stronghold_x87_fldz(cpu)); /* stack overflow */
    assert((stronghold_x87_status_word(cpu) & 0x0241u) == 0x0241u);
    for (unsigned i = 0u; i < 8u; ++i)
        assert(stronghold_x87_fst_m80(cpu, EXT_OUT_VA, true));
    assert(cpu->x87_valid == 0u && cpu->x87_top == 0u);

    /* Empty ST(0) is reported in the x87 status word, not as host UB. */
    assert(!stronghold_x87_fst_m80(cpu, EXT_OUT_VA, true));
    assert((stronghold_x87_status_word(cpu) & 0x0041u) == 0x0041u);
}

static void test_faults_and_indefinite_integer(
    StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory)
{
    stronghold_x87_reset(cpu);
    cpu->exception_code = 0u;
    assert(!stronghold_x87_fld_m32(cpu, GUEST_BASE + GUEST_SIZE - 2u));
    assert(cpu->exception_code == UINT32_C(0xC0000005));

    stronghold_x87_reset(cpu);
    assert(stronghold_guest_write64(
        memory, FLOAT_IN_VA, UINT64_C(0x7FF0000000000000))); /* +infinity */
    assert(stronghold_x87_fld_m64(cpu, FLOAT_IN_VA));
    assert(stronghold_x87_fistp_m32(cpu, INT_OUT_VA));
    assert(read32(memory, INT_OUT_VA) == UINT32_C(0x80000000));
    assert((stronghold_x87_status_word(cpu) & 1u) != 0u);
}


static void test_compare_constants_and_clear(
    StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory)
{
    static const uint8_t pi_ext80[10] = {
        0x35, 0xC2, 0x68, 0x21, 0xA2, 0xDA, 0x0F, 0xC9, 0x00, 0x40
    };
    uint8_t raw[10] = {0};

    stronghold_x87_reset(cpu);
    assert(stronghold_x87_fldpi(cpu));
    assert(stronghold_x87_fst_m80(cpu, EXT_OUT_VA, true));
    assert(stronghold_guest_read_bytes(memory, EXT_OUT_VA, raw, sizeof(raw)));
    assert(memcmp(raw, pi_ext80, sizeof(raw)) == 0);

    /* Ordered compare: ST(0)=1.0 is less than the guest-memory 2.0. */
    assert(stronghold_x87_fld1(cpu));
    assert(stronghold_guest_write64(
        memory, FLOAT_IN_VA, UINT64_C(0x4000000000000000)));
    assert(stronghold_x87_fcom_m64(cpu, FLOAT_IN_VA, 0u, false));
    assert((stronghold_x87_status_word(cpu) & 0x4500u) == 0x0100u);
    assert(stronghold_x87_fcom_m64(cpu, FLOAT_IN_VA, 1u, false));
    assert(cpu->x87_valid == 0u);

    /* Equal register compare sets C3 and FCOMPP pops both operands. */
    assert(stronghold_x87_fld1(cpu));
    assert(stronghold_x87_fld1(cpu));
    assert(stronghold_x87_fcompp(cpu, false));
    assert((stronghold_x87_status_word(cpu) & 0x4500u) == 0x4000u);
    assert(cpu->x87_valid == 0u);

    /* FUCOM treats a quiet NaN as unordered without setting IE. */
    assert(stronghold_guest_write64(
        memory, FLOAT_IN_VA, UINT64_C(0x7FF8000000000001)));
    assert(stronghold_x87_fld1(cpu));
    assert(stronghold_x87_fcom_m64(cpu, FLOAT_IN_VA, 0u, true));
    assert((stronghold_x87_status_word(cpu) & 0x4500u) == 0x4500u);
    assert((stronghold_x87_status_word(cpu) & 1u) == 0u);
    stronghold_x87_fnclex(cpu);
    assert((stronghold_x87_status_word(cpu) & 0x80FFu) == 0u);
    assert(cpu->x87_valid != 0u); /* FNCLEX preserves the register stack. */
    assert(stronghold_x87_fst_m80(cpu, EXT_OUT_VA, true));

    /* FCOM with a quiet NaN raises the masked invalid-operation status bit. */
    assert(stronghold_x87_fld1(cpu));
    assert(stronghold_x87_fcom_m64(cpu, FLOAT_IN_VA, 0u, false));
    assert((stronghold_x87_status_word(cpu) & 1u) != 0u);
    stronghold_x87_fnclex(cpu);
    assert((stronghold_x87_status_word(cpu) & 0x80FFu) == 0u);
    assert(stronghold_x87_fst_m80(cpu, EXT_OUT_VA, true));
}

int main(void)
{
    uint8_t arena[GUEST_SIZE] = {0};
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;

    assert(stronghold_guest_memory_init(
        &memory, arena, GUEST_BASE, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    stronghold_x87_reset(&cpu);
    assert(stronghold_x87_control_word(&cpu) == UINT16_C(0x037F));
    assert(stronghold_x87_status_word(&cpu) == 0u);
    assert(cpu.x87_valid == 0u);

    test_ieee_and_extended_round_trip(&cpu, &memory);
    test_signed_integer_arithmetic(&cpu, &memory);
    test_integer_conversions(&cpu, &memory);
    test_signed_overflow_rounding(&cpu, &memory);
    test_stack_and_status(&cpu, &memory);
    test_faults_and_indefinite_integer(&cpu, &memory);
    test_compare_constants_and_clear(&cpu, &memory);

    puts("x87_raw80: PASS");
    return 0;
}
