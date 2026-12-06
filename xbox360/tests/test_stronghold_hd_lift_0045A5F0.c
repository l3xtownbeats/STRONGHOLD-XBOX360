#include "stronghold_hd_lifts.h"

#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    uint8_t arena[128] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    uint32_t value = 0u;
    const uint32_t return_va = UINT32_C(0x0045A5F9);

    assert(stronghold_guest_memory_init(&memory, arena, 0x1000u,
                                        sizeof(arena)));
    assert(stronghold_guest_write32(&memory, 0x1020u,
                                    UINT32_C(0x7FFFFFFF)));
    assert(stronghold_guest_write32(&memory, 0x1078u, return_va));
    assert(stronghold_guest_write32(&memory, 0x107Cu, 1u));

    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x0045A5F0);
    cpu.gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu.gpr[STRONGHOLD_X86_ECX] = UINT32_C(0x1020);
    cpu.gpr[STRONGHOLD_X86_ESP] = UINT32_C(0x1078);

    stronghold_hd_lift_0045A5F0(&cpu);

    assert(cpu.exception_code == 0u);
    assert(stronghold_guest_read32(&memory, 0x1020u, &value));
    assert(value == UINT32_C(0x80000000));
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(cpu.gpr[STRONGHOLD_X86_ECX] == UINT32_C(0x1020));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == UINT32_C(0x1080));
    assert(cpu.eip == return_va);
    assert(cpu.cf == 0u && cpu.of == 1u && cpu.sf == 1u);
    assert(cpu.zf == 0u && cpu.pf == 1u && cpu.af == 1u);

    /* A fault while fetching [ESP+4] occurs before EAX or memory changes. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x0045A5F0);
    cpu.gpr[STRONGHOLD_X86_EAX] = UINT32_C(0x13572468);
    cpu.gpr[STRONGHOLD_X86_ECX] = UINT32_C(0x1020);
    cpu.gpr[STRONGHOLD_X86_ESP] = UINT32_C(0x2000);
    stronghold_hd_lift_0045A5F0(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_C(0x13572468));
    assert(stronghold_guest_read32(&memory, 0x1020u, &value));
    assert(value == UINT32_C(0x80000000));
    assert(cpu.eip == UINT32_C(0x0045A5F0));

    /* A fault reading [ECX] occurs after MOV EAX,[ESP+4], but before ADD. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x0045A5F0);
    cpu.gpr[STRONGHOLD_X86_EAX] = UINT32_C(0x13572468);
    cpu.gpr[STRONGHOLD_X86_ECX] = UINT32_C(0x2000);
    cpu.gpr[STRONGHOLD_X86_ESP] = UINT32_C(0x1078);
    stronghold_hd_lift_0045A5F0(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(cpu.cf == 0u && cpu.of == 0u && cpu.sf == 0u);
    assert(cpu.eip == UINT32_C(0x0045A5F4));

    /* MOV and ADD commit; RET alone faults because [ESP] is unmapped. */
    assert(stronghold_guest_write32(&memory, 0x1020u,
                                    UINT32_C(0x7FFFFFFF)));
    assert(stronghold_guest_write32(&memory, 0x1000u, 1u));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x0045A5F0);
    cpu.gpr[STRONGHOLD_X86_EAX] = UINT32_C(0x13572468);
    cpu.gpr[STRONGHOLD_X86_ECX] = UINT32_C(0x1020);
    cpu.gpr[STRONGHOLD_X86_ESP] = UINT32_C(0x0FFC);
    stronghold_hd_lift_0045A5F0(&cpu);
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == UINT32_C(0x0FFC));
    assert(stronghold_guest_read32(&memory, 0x1020u, &value));
    assert(value == UINT32_C(0x80000000));
    assert(cpu.cf == 0u && cpu.of == 1u && cpu.sf == 1u);
    assert(cpu.eip == UINT32_C(0x0045A5F6));

    puts("stronghold_hd_lift_0045A5F0: PASS");
    return 0;
}
