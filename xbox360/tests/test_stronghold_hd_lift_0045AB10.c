#include "stronghold_hd_lifts.h"
#include "guest_memory.h"
#include <assert.h>
#include <stdio.h>

enum { BASE=0x1000u, SIZE=0x1000u, STACK=0x1800u, DESC=0x1100u };
static void prepare(StrongholdX86CpuState *cpu,StrongholdGuestMemory *m,
                    uint32_t destination,uint32_t count,uint32_t fill)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory=m;
    cpu->eip=UINT32_C(0x0045AB10);
    cpu->eax=UINT32_C(0x44444444);
    cpu->ecx=DESC;
    cpu->edx=UINT32_C(0x55555555);
    cpu->ebx=UINT32_C(0x11111111);
    cpu->ebp=UINT32_C(0x33333333);
    cpu->esi=UINT32_C(0x66666666);
    cpu->edi=UINT32_C(0x22222222);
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
    uint8_t byte=0u;
    assert(stronghold_guest_memory_init(&memory,arena,BASE,sizeof(arena)));

    /* Positive count writes exactly that many low-AL bytes. */
    prepare(&cpu,&memory,0x1200u,5u,UINT32_C(0xA1B2C3D4));
    for(uint32_t i=0u;i<8u;++i)
        assert(stronghold_guest_write8(&memory,0x1200u+i,0xCCu));
    stronghold_hd_lift_0045AB10(&cpu);
    assert(cpu.exception_code==0u);
    assert(cpu.eax==UINT32_C(0xA1B2C3D4) && cpu.edx==5u);
    assert(cpu.ecx==DESC && cpu.ebx==UINT32_C(0x11111111));
    assert(cpu.edi==UINT32_C(0x22222222) && cpu.ebp==UINT32_C(0x33333333));
    assert(cpu.esp==STACK+4u && cpu.eip==UINT32_C(0x004089AB));
    for(uint32_t i=0u;i<5u;++i)
        assert(stronghold_guest_read8(&memory,0x1200u+i,&byte)&&byte==0xD4u);
    assert(stronghold_guest_read8(&memory,0x1205u,&byte)&&byte==0xCCu);
    assert(cpu.cf==0u && cpu.pf==1u && cpu.af==0u);
    assert(cpu.zf==1u && cpu.sf==0u && cpu.of==0u);

    /* Zero and negative signed counts perform no stores. */
    prepare(&cpu,&memory,0x1240u,0u,0x12345678u);
    assert(stronghold_guest_write8(&memory,0x1240u,0xCCu));
    stronghold_hd_lift_0045AB10(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==0x12345678u);
    assert(stronghold_guest_read8(&memory,0x1240u,&byte)&&byte==0xCCu);
    assert(cpu.zf==1u && cpu.sf==0u);

    prepare(&cpu,&memory,0x1240u,UINT32_MAX,0x12345678u);
    stronghold_hd_lift_0045AB10(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==0x12345678u);
    assert(stronghold_guest_read8(&memory,0x1240u,&byte)&&byte==0xCCu);
    assert(cpu.zf==0u && cpu.sf==1u);

    /* First byte commits; the next destination access faults precisely. */
    prepare(&cpu,&memory,0x1FFFu,2u,UINT32_C(0xA1B2C3D4));
    stronghold_hd_lift_0045AB10(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045AB38));
    assert(cpu.ebx==1u && cpu.edi==0x2000u);
    assert(cpu.eax==UINT32_C(0xA1B2C3D4));
    assert(cpu.esp==STACK-24u && cpu.ebp==STACK-4u);
    assert(stronghold_guest_read8(&memory,0x1FFFu,&byte)&&byte==0xD4u);

    /* The descriptor's first field read is a separately faultable MOV. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory=&memory; cpu.eip=UINT32_C(0x0045AB10);
    cpu.ecx=0x2000u; cpu.esp=STACK;
    stronghold_hd_lift_0045AB10(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045AB16));
    assert(cpu.esp==STACK-16u && cpu.ebp==STACK-4u);

    /* Initial PUSH EBP is atomic when the stack has no lower mapped dword. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory=&memory; cpu.eip=UINT32_C(0x0045AB10);
    cpu.ebp=UINT32_C(0x11223344); cpu.esp=BASE;
    stronghold_hd_lift_0045AB10(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045AB10));
    assert(cpu.esp==BASE && cpu.ebp==UINT32_C(0x11223344));

    puts("stronghold_hd_lift_0045AB10: PASS");
    return 0;
}
