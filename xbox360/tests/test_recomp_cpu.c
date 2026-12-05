#include "guest_memory.h"
#include "recomp_cpu.h"

#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>


static void test_fs_guest_memory(void)
{
    uint8_t arena[256] = { 0u };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    uint8_t byte_value = 0u;
    uint16_t word_value = 0u;
    uint32_t dword_value = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.fs_base = 0x00400080u;

    assert(stronghold_x86_fs_write8(&cpu, 0x04u, 0xA5u));
    assert(stronghold_x86_fs_read8(&cpu, 0x04u, &byte_value));
    assert(byte_value == 0xA5u);

    assert(stronghold_x86_fs_write16(&cpu, 0x06u, 0xBEEFu));
    assert(stronghold_x86_fs_read16(&cpu, 0x06u, &word_value));
    assert(word_value == 0xBEEFu);

    assert(stronghold_x86_fs_write32(&cpu, 0x08u, 0x12345678u));
    assert(stronghold_x86_fs_read32(&cpu, 0x08u, &dword_value));
    assert(dword_value == 0x12345678u);
    assert(cpu.exception_code == 0u);

    /* An FS base plus offset may not wrap the 32-bit guest VA space. */
    cpu.fs_base = 0xFFFFFFF0u;
    assert(!stronghold_x86_fs_read32(&cpu, 0x20u, &dword_value));
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);

    /* A non-wrapping but unmapped FS range is still an access violation. */
    cpu.exception_code = 0u;
    cpu.fs_base = 0x004000F0u;
    assert(!stronghold_x86_fs_write32(&cpu, 0x20u, 0xFFFFFFFFu));
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);

    /* An uninitialized FS base must fail closed rather than read VA zero. */
    cpu.exception_code = 0u;
    cpu.fs_base = 0u;
    assert(!stronghold_x86_fs_read8(&cpu, 0u, &byte_value));
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);
}

static void test_arithmetic_flags(void)
{
    StrongholdX86CpuState cpu;
    stronghold_x86_cpu_reset(&cpu);
    stronghold_x86_eflags_unpack(&cpu, stronghold_x86_eflags_pack(&cpu) | STRONGHOLD_X86_IF | STRONGHOLD_X86_DF);
    assert(stronghold_x86_add32(&cpu, 0x7FFFFFFFu, 1u) == 0x80000000u);
    assert((cpu.eflags & (STRONGHOLD_X86_OF | STRONGHOLD_X86_SF |
                          STRONGHOLD_X86_AF | STRONGHOLD_X86_PF)) ==
           (STRONGHOLD_X86_OF | STRONGHOLD_X86_SF |
            STRONGHOLD_X86_AF | STRONGHOLD_X86_PF));
    assert((cpu.eflags & (STRONGHOLD_X86_CF | STRONGHOLD_X86_ZF)) == 0u);
    assert((cpu.eflags & (STRONGHOLD_X86_IF | STRONGHOLD_X86_DF)) ==
           (STRONGHOLD_X86_IF | STRONGHOLD_X86_DF));

    assert(stronghold_x86_add32(&cpu, 0xFFFFFFFFu, 1u) == 0u);
    assert((cpu.eflags & (STRONGHOLD_X86_CF | STRONGHOLD_X86_AF |
                          STRONGHOLD_X86_ZF | STRONGHOLD_X86_PF)) ==
           (STRONGHOLD_X86_CF | STRONGHOLD_X86_AF |
            STRONGHOLD_X86_ZF | STRONGHOLD_X86_PF));
    assert((cpu.eflags & (STRONGHOLD_X86_OF | STRONGHOLD_X86_SF)) == 0u);

    assert(stronghold_x86_sub32(&cpu, 0u, 1u) == 0xFFFFFFFFu);
    assert((cpu.eflags & (STRONGHOLD_X86_CF | STRONGHOLD_X86_AF |
                          STRONGHOLD_X86_SF | STRONGHOLD_X86_PF)) ==
           (STRONGHOLD_X86_CF | STRONGHOLD_X86_AF |
            STRONGHOLD_X86_SF | STRONGHOLD_X86_PF));
    assert((cpu.eflags & STRONGHOLD_X86_OF) == 0u);

    assert(stronghold_x86_sub32(&cpu, 0x80000000u, 1u) == 0x7FFFFFFFu);
    assert((cpu.eflags & STRONGHOLD_X86_OF) != 0u);
    assert((cpu.eflags & STRONGHOLD_X86_CF) == 0u);

    stronghold_x86_eflags_unpack(&cpu, STRONGHOLD_X86_FIXED |
                 STRONGHOLD_X86_CF | STRONGHOLD_X86_AF | STRONGHOLD_X86_OF);
    assert(stronghold_x86_logic32(&cpu, 0u) == 0u);
    assert((cpu.eflags & (STRONGHOLD_X86_CF | STRONGHOLD_X86_OF)) == 0u);
    assert((cpu.eflags & (STRONGHOLD_X86_AF | STRONGHOLD_X86_ZF |
                          STRONGHOLD_X86_PF)) ==
           (STRONGHOLD_X86_AF | STRONGHOLD_X86_ZF | STRONGHOLD_X86_PF));

    stronghold_x86_eflags_unpack(&cpu, STRONGHOLD_X86_FIXED |
                 STRONGHOLD_X86_CF);
    assert(stronghold_x86_inc32(&cpu, 0x7FFFFFFFu) == 0x80000000u);
    assert((cpu.eflags & (STRONGHOLD_X86_CF | STRONGHOLD_X86_OF)) ==
           (STRONGHOLD_X86_CF | STRONGHOLD_X86_OF));
    assert(stronghold_x86_dec32(&cpu, 0x80000000u) == 0x7FFFFFFFu);
    assert((cpu.eflags & (STRONGHOLD_X86_CF | STRONGHOLD_X86_OF)) ==
           (STRONGHOLD_X86_CF | STRONGHOLD_X86_OF));
    assert(stronghold_x86_add32(NULL, 1u, 2u) == 3u);
}

int main(void)
{
    StrongholdX86CpuState cpu;

    stronghold_x86_cpu_reset(&cpu);
    assert(cpu.eflags == STRONGHOLD_X86_FIXED);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.x87_top == 0u);

    stronghold_x86_eflags_unpack(&cpu, STRONGHOLD_X86_FIXED | STRONGHOLD_X86_CF |
                 STRONGHOLD_X86_ZF | STRONGHOLD_X86_SF |
                 STRONGHOLD_X86_PF | STRONGHOLD_X86_OF);
    assert(cpu.cf == 1u && cpu.zf == 1u && cpu.sf == 1u);
    assert(cpu.pf == 1u && cpu.of == 1u);
    assert(stronghold_x86_eflags_pack(&cpu) ==
           (STRONGHOLD_X86_FIXED | STRONGHOLD_X86_CF |
            STRONGHOLD_X86_ZF | STRONGHOLD_X86_SF |
            STRONGHOLD_X86_PF | STRONGHOLD_X86_OF));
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

    stronghold_x86_eflags_unpack(&cpu, STRONGHOLD_X86_FIXED);
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_A));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_GE));
    assert(stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_G));
    assert(!stronghold_x86_condition(&cpu, STRONGHOLD_X86_CC_BE));
    stronghold_x86_cpu_reset(NULL);

    test_arithmetic_flags();
    test_fs_guest_memory();
    puts("recomp_cpu: PASS");
    return 0;
}
