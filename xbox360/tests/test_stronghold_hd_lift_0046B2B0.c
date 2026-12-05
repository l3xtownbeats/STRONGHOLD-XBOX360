#include "stronghold_hd_lifts.h"

#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>
#include <stdint.h>

enum {
    TEST_BASE = 0x00001000u,
    TEST_SIZE = 0x00008000u,
    TEST_STACK = 0x00002000u,
    TEST_OBJECT = 0x00001100u,
    TEST_RETURN = 0x00401234u,
    TEST_FUNCTION = 0x0046B2B0u,
    TEST_RET_INSN = 0x0046B2C1u
};

static void init_cpu(StrongholdX86CpuState *cpu,
                     StrongholdGuestMemory *memory,
                     uint32_t esp, uint32_t object_va)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory = memory;
    cpu->eip = TEST_FUNCTION;
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu->gpr[STRONGHOLD_X86_ECX] = object_va;
    cpu->gpr[STRONGHOLD_X86_EDX] = UINT32_C(0xAABBCCDD);
    cpu->gpr[STRONGHOLD_X86_ESP] = esp;
    cpu->cf = 1u;
    cpu->pf = 0u;
    cpu->af = 1u;
    cpu->zf = 0u;
    cpu->sf = 1u;
    cpu->of = 1u;
}

static uint32_t slot_address(uint32_t object_va, uint32_t index)
{
    return object_va + index * 4u + UINT32_C(0x6A4);
}

static void prepare_call(StrongholdX86CpuState *cpu,
                         StrongholdGuestMemory *memory,
                         uint32_t index, uint32_t slot_value)
{
    init_cpu(cpu, memory, TEST_STACK, TEST_OBJECT);
    assert(stronghold_guest_write32(memory, TEST_STACK, TEST_RETURN));
    assert(stronghold_guest_write32(memory, TEST_STACK + 4u, index));
    assert(stronghold_guest_write32(
        memory, slot_address(TEST_OBJECT, index), slot_value));
}

int main(void)
{
    uint8_t arena[TEST_SIZE] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;

    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, sizeof(arena)));

    /* A sentinel entry is reported as FALSE. CMP's EFLAGS survive SETNE. */
    prepare_call(&cpu, &memory, 2u, UINT32_MAX);
    stronghold_hd_lift_0046B2B0(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EDX] == 2u);
    assert(cpu.gpr[STRONGHOLD_X86_ECX] == TEST_OBJECT);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK + 8u);
    assert(cpu.eip == TEST_RETURN);
    assert(cpu.cf == 0u && cpu.zf == 1u && cpu.of == 0u && cpu.sf == 0u);

    /* Any non-sentinel value returns TRUE and leaves CMP flags authoritative. */
    prepare_call(&cpu, &memory, 2u, UINT32_C(0x12345678));
    stronghold_hd_lift_0046B2B0(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK + 8u);
    assert(cpu.eip == TEST_RETURN);
    assert(cpu.cf == 1u && cpu.zf == 0u && cpu.of == 0u && cpu.sf == 0u);

    /* A fault on the first MOV must not partially update the x86 state. */
    init_cpu(&cpu, &memory, TEST_BASE + TEST_SIZE - 2u, TEST_OBJECT);
    stronghold_hd_lift_0046B2B0(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == TEST_FUNCTION);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_C(0xDEADBEEF));
    assert(cpu.gpr[STRONGHOLD_X86_EDX] == UINT32_C(0xAABBCCDD));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_BASE + TEST_SIZE - 2u);
    assert(cpu.cf == 1u && cpu.of == 1u);

    /* The argument read and XOR commit; the indexed CMP load then faults. */
    prepare_call(&cpu, &memory, 0u, UINT32_MAX);
    cpu.gpr[STRONGHOLD_X86_ECX] = TEST_BASE + TEST_SIZE - 0x100u;
    stronghold_hd_lift_0046B2B0(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == UINT32_C(0x0046B2B6));
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EDX] == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK);
    assert(cpu.cf == 0u && cpu.of == 0u && cpu.zf == 1u);

    /* RET 4 faults after SETNE; the exact RET EIP and unadvanced ESP remain. */
    init_cpu(&cpu, &memory, TEST_BASE - 4u, TEST_OBJECT);
    assert(stronghold_guest_write32(&memory, TEST_BASE, 0u));
    assert(stronghold_guest_write32(
        &memory, slot_address(TEST_OBJECT, 0u), 0u));
    stronghold_hd_lift_0046B2B0(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_BASE - 4u);
    assert(cpu.eip == TEST_RET_INSN);

    puts("stronghold_hd_lift_0046B2B0: PASS");
    return 0;
}
