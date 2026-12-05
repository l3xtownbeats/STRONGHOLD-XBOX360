#include "stronghold_hd_lifts.h"

#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>

static void prepare_call(StrongholdX86CpuState *cpu,
                         StrongholdGuestMemory *memory,
                         uint32_t argument, uint32_t ecx)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory = memory;
    cpu->eip = UINT32_C(0x00459F10);
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu->gpr[STRONGHOLD_X86_ECX] = ecx;
    cpu->gpr[STRONGHOLD_X86_ESP] = UINT32_C(0x1078);
    cpu->cf = 1u;
    cpu->of = 1u;
    cpu->pf = 1u;
    cpu->af = 1u;
    cpu->zf = 1u;
    cpu->sf = 1u;
    assert(stronghold_guest_write32(memory, 0x1078u,
                                    UINT32_C(0x00459F29)));
    assert(stronghold_guest_write32(memory, 0x107Cu, argument));
}

int main(void)
{
    uint8_t arena[128] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;

    assert(stronghold_guest_memory_init(&memory, arena, 0x1000u,
                                        sizeof(arena)));

    /* Ordinary positive input: 2*250 + ECX + 0x150. */
    prepare_call(&cpu, &memory, 2u, 0x1000u);
    stronghold_hd_lift_00459F10(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.eax == UINT32_C(0x1344));
    assert(cpu.esp == UINT32_C(0x1080));
    assert(cpu.eip == UINT32_C(0x00459F29));
    assert(cpu.cf == 0u && cpu.of == 0u);
    assert(cpu.pf == 1u && cpu.af == 1u && cpu.zf == 1u && cpu.sf == 1u);

    /* Negative signed input does not overflow: -2*250 + 0x1150 = 0xF5C. */
    prepare_call(&cpu, &memory, UINT32_C(0xFFFFFFFE), 0x1000u);
    stronghold_hd_lift_00459F10(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.eax == UINT32_C(0x00000F5C));
    assert(cpu.cf == 0u && cpu.of == 0u);

    /* Signed IMUL overflow sets both CF and OF; LEA preserves them. */
    prepare_call(&cpu, &memory, UINT32_C(0x01000000), 0u);
    stronghold_hd_lift_00459F10(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.eax == UINT32_C(0xFA000150));
    assert(cpu.cf == 1u && cpu.of == 1u);
    assert(cpu.pf == 1u && cpu.af == 1u && cpu.zf == 1u && cpu.sf == 1u);

    /* Fault on MOV EAX,[ESP+4] leaves EAX and flags untouched. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x00459F10);
    cpu.eax = UINT32_C(0x13572468);
    cpu.esp = UINT32_C(0x2000);
    cpu.cf = 1u;
    cpu.of = 1u;
    stronghold_hd_lift_00459F10(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eax == UINT32_C(0x13572468));
    assert(cpu.cf == 1u && cpu.of == 1u);
    assert(cpu.eip == UINT32_C(0x00459F10));

    /* If the MOV succeeds but RET 4 would overflow ESP, EIP must identify
       the RET instruction (not remain at the leaf entry) and ESP is unchanged. */
    {
        uint8_t top_arena[16] = { 0 };
        StrongholdGuestMemory top_memory;
        assert(stronghold_guest_memory_init(
            &top_memory, top_arena, UINT32_C(0xFFFFFFF0), sizeof(top_arena)));
        stronghold_x86_cpu_reset(&cpu);
        cpu.memory = &top_memory;
        cpu.eip = UINT32_C(0x00459F10);
        cpu.ecx = 0u;
        cpu.esp = UINT32_C(0xFFFFFFF8);
        assert(stronghold_guest_write32(
            &top_memory, UINT32_C(0xFFFFFFF8), UINT32_C(0x00459F29)));
        assert(stronghold_guest_write32(
            &top_memory, UINT32_C(0xFFFFFFFC), 2u));
        stronghold_hd_lift_00459F10(&cpu);
        assert(cpu.exception_code == UINT32_C(0xC0000005));
        assert(cpu.eax == UINT32_C(0x00000344));
        assert(cpu.esp == UINT32_C(0xFFFFFFF8));
        assert(cpu.eip == UINT32_C(0x00459F21));
    }

    puts("stronghold_hd_lift_00459F10: PASS");
    return 0;
}
