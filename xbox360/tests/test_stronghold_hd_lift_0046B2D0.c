#include "stronghold_hd_lifts.h"

#include "guest_memory.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

enum {
    TEST_BASE = 0x00001000u,
    TEST_SIZE = 0x00008000u,
    TEST_STACK = 0x00002000u,
    TEST_OBJECT = 0x00001100u,
    TEST_RETURN = 0x00405678u,
    TEST_FUNCTION = 0x0046B2D0u,
    TEST_FIRST_CMP = 0x0046B2D5u,
    TEST_THIRD_CMP = 0x0046B2EBu,
    TEST_RET = 0x0046B32Du
};

static const uint32_t field_offsets[8] = {
    0x6A8u, 0x6ACu, 0x6B0u, 0x6B4u,
    0x6B8u, 0x6BCu, 0x6C0u, 0x6C4u
};

static void init_cpu(StrongholdX86CpuState *cpu,
                     StrongholdGuestMemory *memory,
                     uint32_t object_va, uint32_t esp)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory = memory;
    cpu->eip = TEST_FUNCTION;
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu->gpr[STRONGHOLD_X86_ECX] = object_va;
    cpu->gpr[STRONGHOLD_X86_EDX] = UINT32_C(0x12345678);
    cpu->gpr[STRONGHOLD_X86_ESP] = esp;
    cpu->cf = 1u;
    cpu->pf = 0u;
    cpu->af = 1u;
    cpu->zf = 0u;
    cpu->sf = 1u;
    cpu->of = 1u;
}

static void write_return(StrongholdGuestMemory *memory, uint32_t esp)
{
    assert(stronghold_guest_write32(memory, esp, TEST_RETURN));
}

static void write_fields(StrongholdGuestMemory *memory, uint32_t object_va,
                         const uint32_t values[8])
{
    for (uint32_t i = 0u; i < 8u; ++i)
        assert(stronghold_guest_write32(
            memory, object_va + field_offsets[i], values[i]));
}

int main(void)
{
    uint8_t arena[TEST_SIZE] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    static const uint32_t empty_fields[8] = {
        UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX,
        UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX
    };
    static const uint32_t full_fields[8] = {
        0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u
    };
    static const uint32_t partial_fields[8] = {
        0u, UINT32_MAX, 2u, UINT32_MAX,
        UINT32_MAX, 5u, UINT32_MAX, UINT32_MAX
    };

    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, sizeof(arena)));

    /* No populated entries. Each CMP sees the sentinel and count stays zero. */
    init_cpu(&cpu, &memory, TEST_OBJECT, TEST_STACK);
    write_return(&memory, TEST_STACK);
    write_fields(&memory, TEST_OBJECT, empty_fields);
    stronghold_hd_lift_0046B2D0(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EDX] == UINT32_MAX);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK + 4u);
    assert(cpu.eip == TEST_RETURN);
    assert(cpu.zf == 1u && cpu.cf == 0u && cpu.sf == 0u && cpu.of == 0u);

    /* All eight entries are populated: LEA sets one, seven ADDs reach eight. */
    init_cpu(&cpu, &memory, TEST_OBJECT, TEST_STACK);
    write_return(&memory, TEST_STACK);
    write_fields(&memory, TEST_OBJECT, full_fields);
    stronghold_hd_lift_0046B2D0(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 8u);
    assert(cpu.gpr[STRONGHOLD_X86_EDX] == UINT32_MAX);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK + 4u);
    assert(cpu.eip == TEST_RETURN);
    assert(cpu.zf == 0u && cpu.cf == 0u && cpu.sf == 0u && cpu.of == 0u);

    /* Four populated entries are counted; a sentinel final slot leaves CMP
       flags (rather than a previous ADD's flags) visible to the caller. */
    init_cpu(&cpu, &memory, TEST_OBJECT, TEST_STACK);
    write_return(&memory, TEST_STACK);
    write_fields(&memory, TEST_OBJECT, partial_fields);
    stronghold_hd_lift_0046B2D0(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 3u);
    assert(cpu.zf == 1u && cpu.cf == 0u && cpu.sf == 0u && cpu.of == 0u);

    /* Fault on the first field read leaves the registers/flags from XOR intact. */
    init_cpu(&cpu, &memory, UINT32_C(0xFFFFFF00), TEST_STACK);
    write_return(&memory, TEST_STACK);
    stronghold_hd_lift_0046B2D0(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == TEST_FIRST_CMP);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EDX] == UINT32_MAX);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK);
    assert(cpu.zf == 1u && cpu.cf == 0u);

    /* The first two CMPs complete (one active, one sentinel); the third
       field lies beyond the guest mapping and faults at its exact PC. */
    {
        const uint32_t near_end_object =
            TEST_BASE + TEST_SIZE - UINT32_C(0x6B0);
        init_cpu(&cpu, &memory, near_end_object, TEST_STACK);
        write_return(&memory, TEST_STACK);
        assert(stronghold_guest_write32(
            &memory, near_end_object + field_offsets[0], 0u));
        assert(stronghold_guest_write32(
            &memory, near_end_object + field_offsets[1], UINT32_MAX));
        stronghold_hd_lift_0046B2D0(&cpu);
        assert(cpu.exception_code == UINT32_C(0xC0000005));
        assert(cpu.eip == TEST_THIRD_CMP);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK);
        assert(cpu.zf == 1u && cpu.cf == 0u);
    }

    /* All eight reads commit, then RET faults on an unmapped return address. */
    init_cpu(&cpu, &memory, TEST_OBJECT, TEST_BASE - 4u);
    write_fields(&memory, TEST_OBJECT, full_fields);
    stronghold_hd_lift_0046B2D0(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == TEST_RET);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 8u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_BASE - 4u);

    puts("stronghold_hd_lift_0046B2D0: PASS");
    return 0;
}
