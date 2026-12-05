#include "stronghold_hd_lifts.h"
#include "guest_memory.h"
#include <assert.h>
#include <stdio.h>

enum { BASE=0x1000u, SIZE=0x1000u, STACK=0x1800u, DESC=0x1100u };
static void prepare(StrongholdX86CpuState *cpu,StrongholdGuestMemory *m,
                    uint32_t destination,uint32_t count,uint32_t fill)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory=m; cpu->eip=UINT32_C(0x0045AB50);
    cpu->eax=UINT32_C(0x44444444); cpu->ecx=DESC;
    cpu->edx=UINT32_C(0x55555555); cpu->ebx=UINT32_C(0x11111111);
    cpu->ebp=UINT32_C(0x33333333); cpu->edi=UINT32_C(0x22222222);
    cpu->esp=STACK;
    assert(stronghold_guest_write32(m,STACK,UINT32_C(0x004089AB)));
    assert(stronghold_guest_write32(m,DESC+4u,destination));
    assert(stronghold_guest_write32(m,DESC+8u,count));
    assert(stronghold_guest_write32(m,DESC+12u,fill));
}
int main(void)
{
    uint8_t arena[SIZE]={0};
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    uint16_t word=0u;
    assert(stronghold_guest_memory_init(&memory,arena,BASE,sizeof(arena)));

    /* Odd byte count rounds up to a full final word in the original loop. */
    prepare(&cpu,&memory,0x1200u,3u,UINT32_C(0xA1B2C3D4));
    for(uint32_t i=0u;i<6u;++i)
        assert(stronghold_guest_write8(&memory,0x1200u+i,0xCCu));
    stronghold_hd_lift_0045AB50(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==UINT32_C(0xA1B2C3D4));
    assert(cpu.ebx==UINT32_C(0x11111111) && cpu.edi==UINT32_C(0x22222222));
    assert(cpu.ebp==UINT32_C(0x33333333));
    assert(cpu.esp==STACK+4u && cpu.eip==UINT32_C(0x004089AB));
    assert(stronghold_guest_read16(&memory,0x1200u,&word)&&word==0xC3D4u);
    assert(stronghold_guest_read16(&memory,0x1202u,&word)&&word==0xC3D4u);
    assert(stronghold_guest_read8(&memory,0x1204u,(uint8_t *)&word)&&
           (uint8_t)word==0xCCu);
    assert(cpu.zf==1u && cpu.sf==0u && cpu.cf==0u);

    /* Zero and negative signed counts perform no writes. */
    prepare(&cpu,&memory,0x1240u,0u,0x12345678u);
    assert(stronghold_guest_write16(&memory,0x1240u,0xCCCCu));
    stronghold_hd_lift_0045AB50(&cpu);
    assert(stronghold_guest_read16(&memory,0x1240u,&word)&&word==0xCCCCu);
    assert(cpu.exception_code==0u && cpu.zf==1u);

    prepare(&cpu,&memory,0x1240u,UINT32_MAX,0x12345678u);
    stronghold_hd_lift_0045AB50(&cpu);
    assert(stronghold_guest_read16(&memory,0x1240u,&word)&&word==0xCCCCu);
    assert(cpu.exception_code==0u && cpu.sf==1u && cpu.zf==0u);

    /* First word commits; the second word faults at the exact store. */
    prepare(&cpu,&memory,0x1FFEu,4u,UINT32_C(0xA1B2C3D4));
    stronghold_hd_lift_0045AB50(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045AB78));
    assert(cpu.ebx==2u && cpu.edi==0x2000u);
    assert(cpu.esp==STACK-24u && cpu.ebp==STACK-4u);
    assert(stronghold_guest_read16(&memory,0x1FFEu,&word)&&word==0xC3D4u);

    puts("stronghold_hd_lift_0045AB50: PASS");
    return 0;
}
