#include "stronghold_hd_lifts.h"

#include "guest_memory.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    uint8_t arena[128] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    const uint32_t return_va = UINT32_C(0x005508EA);

    assert(stronghold_guest_memory_init(&memory, arena, 0x1000u,
                                        sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x0045A3D0);
    cpu.gpr[STRONGHOLD_X86_EAX] = UINT32_C(0xDEADBEEF);
    cpu.gpr[STRONGHOLD_X86_ECX] = UINT32_C(0x12345678);
    cpu.gpr[STRONGHOLD_X86_ESP] = UINT32_C(0x107C);
    cpu.cf = 1u;
    cpu.pf = 1u;
    cpu.af = 1u;
    cpu.zf = 1u;
    cpu.sf = 1u;
    cpu.of = 1u;
    assert(stronghold_guest_write32(&memory, 0x107Cu, return_va));

    stronghold_hd_lift_0045A3D0(&cpu);

    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_C(0x12345678));
    assert(cpu.gpr[STRONGHOLD_X86_ECX] == UINT32_C(0x12345678));
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == UINT32_C(0x1080));
    assert(cpu.eip == return_va);
    assert(cpu.cf == 1u && cpu.pf == 1u && cpu.af == 1u);
    assert(cpu.zf == 1u && cpu.sf == 1u && cpu.of == 1u);

    /* A RET stack read outside the guest arena faults closed. MOV has already
     * executed, matching the original instruction order. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.eip = UINT32_C(0x0045A3D0);
    cpu.gpr[STRONGHOLD_X86_ECX] = UINT32_C(0xCAFEBABE);
    cpu.gpr[STRONGHOLD_X86_ESP] = UINT32_C(0x2000);
    stronghold_hd_lift_0045A3D0(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_C(0xCAFEBABE));
    assert(cpu.exception_code == UINT32_C(0xC0000005));
    assert(cpu.eip == UINT32_C(0x0045A3D2));

    puts("stronghold_hd_lift_0045A3D0: PASS");
    return 0;
}
