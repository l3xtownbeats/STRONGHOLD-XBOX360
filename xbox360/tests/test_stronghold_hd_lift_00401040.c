#include "stronghold_hd_lifts.h"

#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    TEST_BASE = 0x00400000u,
    TEST_MEMORY_SIZE = 0x00300000u,
    TEST_STACK = 0x005FF000u
};

static void prepare(StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory,
                    uint32_t ecx, uint32_t esp, uint32_t first_arg,
                    uint32_t second_arg)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory = memory;
    cpu->eip = UINT32_C(0x00401040);
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu->gpr[STRONGHOLD_X86_ECX] = ecx;
    cpu->gpr[STRONGHOLD_X86_ESP] = esp;
    cpu->cf = 1u;
    cpu->pf = 1u;
    cpu->af = 1u;
    cpu->zf = 1u;
    cpu->sf = 1u;
    cpu->of = 1u;
    assert(stronghold_guest_write32(memory, esp, UINT32_C(0x004C3779)));
    assert(stronghold_guest_write32(memory, esp + 4u, first_arg));
    assert(stronghold_guest_write32(memory, esp + 8u, second_arg));
}

int main(void)
{
    uint8_t *arena = (uint8_t *)calloc(TEST_MEMORY_SIZE, 1u);
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    uint32_t value = 0u;
    const uint32_t index = UINT32_C(0x621CC);
    const uint32_t element_va = TEST_BASE + index * 4u;

    assert(arena != NULL);
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_MEMORY_SIZE));

    /* Seven original direct call sites; this case checks indexed lookup + ADD. */
    prepare(&cpu, &memory, TEST_BASE, TEST_STACK, 1u, 1u);
    assert(stronghold_guest_write32(&memory, element_va,
                                    UINT32_C(0x7FFFFFFF)));
    stronghold_hd_lift_00401040(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.eax == UINT32_C(0x80000000));
    assert(cpu.esp == TEST_STACK + 12u);
    assert(cpu.eip == UINT32_C(0x004C3779));
    assert(cpu.cf == 0u && cpu.of == 1u && cpu.sf == 1u);
    assert(cpu.zf == 0u && cpu.pf == 1u && cpu.af == 1u);

    /* A fault on the indexed MOV occurs after LEA updates EAX. */
    prepare(&cpu, &memory, TEST_BASE, TEST_STACK, 5u,
            UINT32_C(0x10000000));
    stronghold_hd_lift_00401040(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eax == UINT32_C(0x300621C9));
    assert(cpu.esp == TEST_STACK);
    assert(cpu.eip == UINT32_C(0x0040104B));
    assert(cpu.cf == 1u && cpu.of == 1u);

    /* [ESP+8] can be readable while [ESP+4] faults. The indexed MOV commits
     * first, so EAX retains the loaded element when the final ADD faults. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x00401040);
    cpu.gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu.gpr[STRONGHOLD_X86_ECX] = TEST_BASE;
    cpu.gpr[STRONGHOLD_X86_ESP] = TEST_BASE - 8u;
    cpu.cf = 1u;
    cpu.of = 1u;
    cpu.pf = 1u;
    cpu.af = 1u;
    cpu.zf = 1u;
    cpu.sf = 1u;
    assert(stronghold_guest_write32(&memory, TEST_BASE, 0u));
    assert(stronghold_guest_write32(
        &memory, TEST_BASE + UINT32_C(0x621C9) * 4u,
        UINT32_C(0xABCDEF01)));
    stronghold_hd_lift_00401040(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eax == UINT32_C(0xABCDEF01));
    assert(cpu.esp == TEST_BASE - 8u);
    assert(cpu.eip == UINT32_C(0x0040104E));
    assert(cpu.cf == 1u && cpu.of == 1u);


    /* The first stack operand faults before any register or flag update. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x00401040);
    cpu.eax = UINT32_C(0xDEADBEEF);
    cpu.ecx = TEST_BASE;
    cpu.esp = TEST_BASE + TEST_MEMORY_SIZE;
    cpu.cf = 1u;
    cpu.of = 1u;
    stronghold_hd_lift_00401040(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eax == UINT32_C(0xDEADBEEF));
    assert(cpu.esp == TEST_BASE + TEST_MEMORY_SIZE);
    assert(cpu.eip == UINT32_C(0x00401040));
    assert(cpu.cf == 1u && cpu.of == 1u);

    /* All data operations commit; only RET faults on the unmapped [ESP]. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x00401040);
    cpu.eax = UINT32_C(0xDEADBEEF);
    cpu.ecx = TEST_BASE;
    cpu.esp = TEST_BASE - 4u;
    assert(stronghold_guest_write32(&memory, TEST_BASE, 1u));
    assert(stronghold_guest_write32(&memory, TEST_BASE + 4u, 1u));
    assert(stronghold_guest_write32(&memory, element_va, UINT32_C(0x7FFFFFFF)));
    stronghold_hd_lift_00401040(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eax == UINT32_C(0x80000000));
    assert(cpu.esp == TEST_BASE - 4u);
    assert(cpu.eip == UINT32_C(0x00401052));
    assert(cpu.cf == 0u && cpu.of == 1u && cpu.sf == 1u);
    assert(stronghold_guest_read32(&memory, element_va, &value));
    assert(value == UINT32_C(0x7FFFFFFF));
    free(arena);
    puts("stronghold_hd_lift_00401040: PASS");
    return 0;
}
