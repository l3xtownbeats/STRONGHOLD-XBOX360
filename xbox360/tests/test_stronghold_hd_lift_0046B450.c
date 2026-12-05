#include "stronghold_hd_lifts.h"

#include "guest_memory.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

enum {
    TEST_BASE = 0x00A00000u,
    TEST_SIZE = 0x00020000u,
    TEST_STACK = 0x00A01000u,
    TEST_OBJECT = 0x00A10000u,
    TEST_RETURN = 0x00405678u,
    TEST_FUNCTION = 0x0046B450u,
    TEST_CATEGORY_TABLE = 0x00A0B764u,
    TEST_PUSH_INSN = 0x0046B45Bu,
    TEST_FIRST_ENTRY_CMP = 0x0046B461u,
    TEST_FIRST_CATEGORY_CMP = 0x0046B469u
};

static const uint32_t entry_offsets[8] = {
    0x6A8u, 0x6ACu, 0x6B0u, 0x6B4u,
    0x6B8u, 0x6BCu, 0x6C0u, 0x6C4u
};

static const uint32_t category_addresses[8] = {
    0x00A0B768u, 0x00A0B76Cu,
    0x00A0B770u, 0x00A0B774u,
    0x00A0B778u, 0x00A0B77Cu,
    0x00A0B780u, 0x00A0B784u
};

static void init_cpu(StrongholdX86CpuState *cpu,
                     StrongholdGuestMemory *memory,
                     uint32_t object_va, uint32_t esp,
                     uint32_t category_index)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory = memory;
    cpu->eip = TEST_FUNCTION;
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu->gpr[STRONGHOLD_X86_ECX] = object_va;
    cpu->gpr[STRONGHOLD_X86_EDX] = UINT32_C(0xAABBCCDD);
    cpu->gpr[STRONGHOLD_X86_ESI] = UINT32_C(0x13572468);
    cpu->gpr[STRONGHOLD_X86_ESP] = esp;
    cpu->cf = 1u;
    cpu->pf = 0u;
    cpu->af = 1u;
    cpu->zf = 0u;
    cpu->sf = 1u;
    cpu->of = 1u;
    assert(stronghold_guest_write32(
        memory, esp, TEST_RETURN));
    assert(stronghold_guest_write32(
        memory, esp + 4u, category_index));
}

static void write_entries(StrongholdGuestMemory *memory,
                          uint32_t object_va, const uint32_t values[8])
{
    for (uint32_t i = 0u; i < 8u; ++i)
        assert(stronghold_guest_write32(
            memory, object_va + entry_offsets[i], values[i]));
}

static void write_categories(StrongholdGuestMemory *memory,
                             const uint32_t values[8])
{
    for (uint32_t i = 0u; i < 8u; ++i)
        assert(stronghold_guest_write32(
            memory, category_addresses[i], values[i]));
}

static void prepare(StrongholdX86CpuState *cpu,
                    StrongholdGuestMemory *memory,
                    uint32_t entries[8], uint32_t categories[8],
                    uint32_t selected_key)
{
    init_cpu(cpu, memory, TEST_OBJECT, TEST_STACK, 3u);
    assert(stronghold_guest_write32(
        memory, TEST_CATEGORY_TABLE + 3u * 4u, selected_key));
    write_entries(memory, TEST_OBJECT, entries);
    write_categories(memory, categories);
}

int main(void)
{
    uint8_t arena[TEST_SIZE] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    const uint32_t selected_key = UINT32_C(0xC0FFEE00);
    const uint32_t other_key = UINT32_C(0xC0FFEE01);
    static const uint32_t empty_entries[8] = {
        UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX,
        UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX
    };
    static const uint32_t full_entries[8] = {
        0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u
    };
    static const uint32_t matching_categories[8] = {
        0xC0FFEE00u, 0xC0FFEE00u, 0xC0FFEE00u, 0xC0FFEE00u,
        0xC0FFEE00u, 0xC0FFEE00u, 0xC0FFEE00u, 0xC0FFEE00u
    };
    static const uint32_t mixed_entries[8] = {
        0u, 1u, UINT32_MAX, 3u,
        4u, UINT32_MAX, 6u, UINT32_MAX
    };
    static const uint32_t mixed_categories[8] = {
        0xC0FFEE00u, 0xC0FFEE01u, 0xC0FFEE00u, 0xC0FFEE00u,
        0xC0FFEE00u, 0xC0FFEE01u, 0xC0FFEE00u, 0xC0FFEE01u
    };

    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, sizeof(arena)));

    /* Empty handle table: no active non-sentinel entries match. */
    prepare(&cpu, &memory, (uint32_t *)empty_entries,
            (uint32_t *)matching_categories, selected_key);
    stronghold_hd_lift_0046B450(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EDX] == selected_key);
    assert(cpu.gpr[STRONGHOLD_X86_ESI] == UINT32_C(0x13572468));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK + 8u);
    assert(cpu.eip == TEST_RETURN);
    assert(cpu.zf == 1u && cpu.cf == 0u && cpu.sf == 0u && cpu.of == 0u);

    /* All eight entries are active and all category slots match the key. */
    prepare(&cpu, &memory, (uint32_t *)full_entries,
            (uint32_t *)matching_categories, selected_key);
    stronghold_hd_lift_0046B450(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 8u);
    assert(cpu.gpr[STRONGHOLD_X86_EDX] == selected_key);
    assert(cpu.gpr[STRONGHOLD_X86_ESI] == UINT32_C(0x13572468));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK + 8u);
    assert(cpu.eip == TEST_RETURN);
    assert(cpu.zf == 0u && cpu.cf == 0u && cpu.sf == 0u && cpu.of == 0u);

    /* Only two active slots have the requested global category. */
    prepare(&cpu, &memory, (uint32_t *)mixed_entries,
            (uint32_t *)mixed_categories, selected_key);
    stronghold_hd_lift_0046B450(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 2u);
    assert(cpu.gpr[STRONGHOLD_X86_ESI] == UINT32_C(0x13572468));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK + 8u);
    assert(cpu.eip == TEST_RETURN);

    /* Invalid category-table index faults before PUSH ESI or EAX/XOR. */
    init_cpu(&cpu, &memory, TEST_OBJECT, TEST_STACK, UINT32_C(0x10000));
    stronghold_hd_lift_0046B450(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == UINT32_C(0x0046B454));
    assert(cpu.gpr[STRONGHOLD_X86_EDX] == UINT32_C(0x10000));
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_C(0xDEADBEEF));
    assert(cpu.gpr[STRONGHOLD_X86_ESI] == UINT32_C(0x13572468));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK);

    /* PUSH ESI faults when ESP is exactly at the lower edge of the mapping. */
    init_cpu(&cpu, &memory, TEST_OBJECT, TEST_BASE, 3u);
    assert(stronghold_guest_write32(
        &memory, TEST_CATEGORY_TABLE + 3u * 4u, selected_key));
    stronghold_hd_lift_0046B450(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == TEST_PUSH_INSN);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_C(0xDEADBEEF));
    assert(cpu.gpr[STRONGHOLD_X86_ESI] == UINT32_C(0x13572468));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_BASE);

    /* First object-slot CMP faults after category lookup, PUSH, OR and XOR.
       The saved original ESI remains in guest memory below ESP. */
    {
        const uint32_t bad_object =
            TEST_BASE + TEST_SIZE - UINT32_C(0x6A8) + 1u;
        init_cpu(&cpu, &memory, bad_object, TEST_STACK, 3u);
        assert(stronghold_guest_write32(
            &memory, TEST_CATEGORY_TABLE + 3u * 4u, selected_key));
        stronghold_hd_lift_0046B450(&cpu);
        assert(cpu.exception_code == UINT32_C(0xC0000005));
        assert(cpu.eip == TEST_FIRST_ENTRY_CMP);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EDX] == selected_key);
        assert(cpu.gpr[STRONGHOLD_X86_ESI] == UINT32_MAX);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == TEST_STACK - 4u);
        {
            uint32_t saved_esi = 0u;
            assert(stronghold_guest_read32(
                &memory, TEST_STACK - 4u, &saved_esi));
            assert(saved_esi == UINT32_C(0x13572468));
        }
    }

    /* If the first category read faults, the object CMP and PUSH have
       already committed but EAX remains zero and the guest saved ESI is intact.
       The mapping begins above the absolute category array while retaining
       the indexed category-key slot and object fields. */
    {
        static uint8_t short_arena[0x20000];
        StrongholdGuestMemory short_memory;
        const uint32_t short_base = UINT32_C(0x00A10000);
        const uint32_t short_object = UINT32_C(0x00A11000);
        const uint32_t selected_index = UINT32_C(0x16127);
        const uint32_t short_stack = UINT32_C(0x00A1F000);
        assert(stronghold_guest_memory_init(
            &short_memory, short_arena, short_base, sizeof(short_arena)));
        init_cpu(&cpu, &short_memory, short_object, short_stack, selected_index);
        assert(stronghold_guest_write32(
            &short_memory, short_base, selected_key));
        assert(stronghold_guest_write32(
            &short_memory, short_object + entry_offsets[0], 0u));
        stronghold_hd_lift_0046B450(&cpu);
        assert(cpu.exception_code == UINT32_C(0xC0000005));
        assert(cpu.eip == TEST_FIRST_CATEGORY_CMP);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EDX] == selected_key);
        assert(cpu.gpr[STRONGHOLD_X86_ESI] == UINT32_MAX);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == short_stack - 4u);
    }

    puts("stronghold_hd_lift_0046B450: PASS");
    return 0;
}
