#include "stronghold_hd_lifts.h"
#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    TEST_BASE = 0x00400000u,
    TEST_MEMORY_SIZE = 0x00200000u,
    TEST_TABLE = TEST_BASE + 0x00010000u,
    TEST_STACK = TEST_BASE + TEST_MEMORY_SIZE - 0x1000u,
    FUNCTION_ENTRY = 0x00401000u,
    RETURN_VA = 0x004C3779u
};

static uint32_t table_cell(uint32_t x, uint32_t y)
{
    return TEST_TABLE + UINT32_C(0xBC) + y * 400u + x;
}

static void prepare(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    uint32_t ecx,
    uint32_t esp,
    uint32_t x,
    uint32_t y)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory = memory;
    cpu->eip = FUNCTION_ENTRY;
    cpu->eax = UINT32_C(0xDEADBEEF);
    cpu->edx = UINT32_C(0xAABBCCDD);
    cpu->ecx = ecx;
    cpu->esp = esp;
    cpu->cf = 1u;
    cpu->pf = 1u;
    cpu->af = 1u;
    cpu->zf = 1u;
    cpu->sf = 1u;
    cpu->of = 1u;
    assert(stronghold_guest_write32(memory, esp, RETURN_VA));
    assert(stronghold_guest_write32(memory, esp + 4u, x));
    assert(stronghold_guest_write32(memory, esp + 8u, y));
}

int main(void)
{
    uint8_t *arena = (uint8_t *)calloc(TEST_MEMORY_SIZE, 1u);
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;

    assert(arena != NULL);
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_MEMORY_SIZE));

    /* True: maximum valid coordinates, row-major index 399*400+399. */
    prepare(&cpu, &memory, TEST_TABLE, TEST_STACK, 399u, 399u);
    assert(stronghold_guest_write8(&memory, table_cell(399u, 399u), 0x7Fu));
    stronghold_hd_lift_00401000(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.eax == 1u && cpu.edx == 399u);
    assert(cpu.esp == TEST_STACK + 12u && cpu.eip == RETURN_VA);
    assert(cpu.cf == 0u && cpu.zf == 0u && cpu.sf == 0u);
    assert(cpu.of == 0u && cpu.pf == 0u && cpu.af == 0u);

    /* False: valid coordinate but a zero table byte. */
    prepare(&cpu, &memory, TEST_TABLE, TEST_STACK, 7u, 9u);
    assert(stronghold_guest_write8(&memory, table_cell(7u, 9u), 0u));
    stronghold_hd_lift_00401000(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.eax == 0u);
    assert(cpu.esp == TEST_STACK + 12u && cpu.eip == RETURN_VA);
    assert(cpu.cf == 0u && cpu.zf == 1u && cpu.pf == 1u);

    /* Both coordinates are checked as unsigned values against 399. */
    prepare(&cpu, &memory, TEST_TABLE, TEST_STACK, 400u, 1u);
    stronghold_hd_lift_00401000(&cpu);
    assert(cpu.exception_code == 0u && cpu.eax == 0u);
    assert(cpu.esp == TEST_STACK + 12u && cpu.eip == RETURN_VA);
    assert(cpu.cf == 0u && cpu.zf == 1u);
    prepare(&cpu, &memory, TEST_TABLE, TEST_STACK, 1u, 400u);
    stronghold_hd_lift_00401000(&cpu);
    assert(cpu.exception_code == 0u && cpu.eax == 0u);
    assert(cpu.esp == TEST_STACK + 12u && cpu.eip == RETURN_VA);
    prepare(&cpu, &memory, TEST_TABLE, TEST_STACK, UINT32_MAX, 1u);
    stronghold_hd_lift_00401000(&cpu);
    assert(cpu.exception_code == 0u && cpu.eax == 0u);
    assert(cpu.esp == TEST_STACK + 12u && cpu.eip == RETURN_VA);

    /* A first stack-argument fault occurs before EDX changes. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = FUNCTION_ENTRY;
    cpu.eax = UINT32_C(0xDEADBEEF);
    cpu.edx = UINT32_C(0xAABBCCDD);
    cpu.ecx = TEST_TABLE;
    cpu.esp = TEST_BASE + TEST_MEMORY_SIZE - 2u;
    stronghold_hd_lift_00401000(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == FUNCTION_ENTRY && cpu.edx == UINT32_C(0xAABBCCDD));
    assert(cpu.esp == TEST_BASE + TEST_MEMORY_SIZE - 2u);

    /* A second-argument fault preserves the completed EDX load and CMP. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = FUNCTION_ENTRY;
    cpu.eax = UINT32_C(0xDEADBEEF);
    cpu.ecx = TEST_TABLE;
    cpu.esp = TEST_BASE + TEST_MEMORY_SIZE - 8u;
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 3u));
    stronghold_hd_lift_00401000(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == UINT32_C(0x0040100C));
    assert(cpu.edx == 3u && cpu.eax == UINT32_C(0xDEADBEEF));
    assert(cpu.esp == TEST_BASE + TEST_MEMORY_SIZE - 8u);

    /* A cell-byte fault occurs after the index calculation and ADD. */
    prepare(&cpu, &memory, TEST_BASE + TEST_MEMORY_SIZE - 0x80u,
            TEST_STACK, 4u, 5u);
    stronghold_hd_lift_00401000(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == UINT32_C(0x0040101F));
    assert(cpu.edx == 4u && cpu.eax == 2004u);
    assert(cpu.esp == TEST_STACK);

    /* RET can fault after the successful lookup; the result remains committed. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = FUNCTION_ENTRY;
    cpu.ecx = TEST_TABLE;
    cpu.esp = TEST_BASE - 4u; /* [ESP] is outside the guest arena */
    assert(stronghold_guest_write32(&memory, TEST_BASE, 2u));
    assert(stronghold_guest_write32(&memory, TEST_BASE + 4u, 3u));
    assert(stronghold_guest_write8(&memory, table_cell(2u, 3u), 1u));
    stronghold_hd_lift_00401000(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == UINT32_C(0x0040102E));
    assert(cpu.eax == 1u && cpu.esp == TEST_BASE - 4u);

    free(arena);
    puts("stronghold_hd_lift_00401000: PASS");
    return 0;
}
