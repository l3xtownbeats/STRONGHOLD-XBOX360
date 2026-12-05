#include "recomp_call.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    uint8_t arena[128] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    uint32_t value = 0u;

    assert(stronghold_guest_memory_init(&memory, arena, 0x1000u,
                                        sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x1080u;
    cpu.eip = 0x00401234u;

    assert(stronghold_x86_push32(&cpu, &memory, 0xAABBCCDDu));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x107Cu);
    assert(stronghold_guest_read32(&memory, 0x107Cu, &value));
    assert(value == 0xAABBCCDDu);
    assert(stronghold_x86_pop32(&cpu, &memory, &value));
    assert(value == 0xAABBCCDDu);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x1080u);

    assert(stronghold_x86_push32(&cpu, &memory, 0x11111111u));
    assert(stronghold_x86_push32(&cpu, &memory, 0x22222222u));
    assert(stronghold_x86_call32(&cpu, &memory, 0x00402000u));
    assert(cpu.eip == 0x00402000u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x1074u);
    assert(stronghold_x86_ret32(&cpu, &memory, 8u));
    assert(cpu.eip == 0x00401234u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x1080u);

    cpu.gpr[STRONGHOLD_X86_ESP] = 0x1000u;
    assert(!stronghold_x86_push32(&cpu, &memory, 1u));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x1000u);
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x1080u;
    assert(!stronghold_x86_pop32(&cpu, &memory, &value));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x1080u);
    assert(!stronghold_x86_ret32(&cpu, &memory, 0u));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x1080u);
    assert(!stronghold_x86_call32(NULL, &memory, 0u));

    puts("recomp_call: PASS");
    return 0;
}
