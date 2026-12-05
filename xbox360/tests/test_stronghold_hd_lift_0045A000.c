#include "stronghold_hd_lifts.h"

#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>

static void setup(StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory,
                  uint32_t ecx, uint32_t esp, uint32_t return_va)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory = memory;
    cpu->eip = UINT32_C(0x0045A000);
    cpu->gpr[STRONGHOLD_X86_ECX] = ecx;
    cpu->gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu->gpr[STRONGHOLD_X86_EDX] = UINT32_C(0x13572468);
    cpu->gpr[STRONGHOLD_X86_ESP] = esp;
    cpu->cf = 1u;
    cpu->pf = 1u;
    cpu->af = 1u;
    cpu->zf = 1u;
    cpu->sf = 1u;
    cpu->of = 1u;
    assert(stronghold_guest_write32(memory, esp, return_va));
}

int main(void)
{
    uint8_t arena[0x200] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    uint32_t value = 0u;

    assert(stronghold_guest_memory_init(&memory, arena, 0x1000u,
                                        sizeof(arena)));

    /* index=3, source=[0x1020+3*4+0x90], destination=...+0xD0. */
    setup(&cpu, &memory, 0x1020u, 0x11F8u, 0x0047B5BFu);
    assert(stronghold_guest_write32(&memory, 0x1020u, 3u));
    assert(stronghold_guest_write32(&memory, 0x10BCu, 0xCAFEBABEu));
    stronghold_hd_lift_0045A000(&cpu);
    assert(cpu.exception_code == 0u);
    assert(cpu.eax == 3u);
    assert(cpu.edx == UINT32_C(0xCAFEBABE));
    assert(stronghold_guest_read32(&memory, 0x10FCu, &value));
    assert(value == UINT32_C(0xCAFEBABE));
    assert(cpu.esp == 0x11FCu);
    assert(cpu.eip == UINT32_C(0x0047B5BF));
    assert(cpu.cf == 1u && cpu.pf == 1u && cpu.af == 1u);
    assert(cpu.zf == 1u && cpu.sf == 1u && cpu.of == 1u);

    /* A source-read fault occurs after MOV EAX,[ECX], but before EDX changes. */
    setup(&cpu, &memory, 0x1020u, 0x11F8u, 0x0047B5BFu);
    assert(stronghold_guest_write32(&memory, 0x1020u, 0x1000u));
    stronghold_hd_lift_0045A000(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eax == 0x1000u);
    assert(cpu.edx == UINT32_C(0x13572468));
    assert(cpu.esp == 0x11F8u);
    assert(cpu.eip == UINT32_C(0x0045A002));

    /* Destination-write fault occurs after both source load and EDX update. */
    setup(&cpu, &memory, 0x1140u, 0x11F8u, 0x0047B5BFu);
    assert(stronghold_guest_write32(&memory, 0x1140u, 0u));
    assert(stronghold_guest_write32(&memory, 0x11D0u, 0x0BADF00Du));
    stronghold_hd_lift_0045A000(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eax == 0u);
    assert(cpu.edx == UINT32_C(0x0BADF00D));
    assert(cpu.esp == 0x11F8u);
    assert(cpu.eip == UINT32_C(0x0045A000));

    /* Both loads and the store commit; only RET faults on [ESP]. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x0045A000);
    cpu.gpr[STRONGHOLD_X86_ECX] = 0x1020u;
    cpu.gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu.gpr[STRONGHOLD_X86_EDX] = UINT32_C(0x13572468);
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x0FFCu;
    assert(stronghold_guest_write32(&memory, 0x1020u, 3u));
    assert(stronghold_guest_write32(&memory, 0x10BCu, UINT32_C(0xCAFEBABE)));
    stronghold_hd_lift_0045A000(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eax == 3u && cpu.edx == UINT32_C(0xCAFEBABE));
    assert(cpu.esp == 0x0FFCu);
    assert(cpu.eip == UINT32_C(0x0045A010));
    assert(stronghold_guest_read32(&memory, 0x10FCu, &value));
    assert(value == UINT32_C(0xCAFEBABE));
    puts("stronghold_hd_lift_0045A000: PASS");
    return 0;
}
