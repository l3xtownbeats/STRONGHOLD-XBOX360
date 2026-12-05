#include "stronghold_hd_lifts.h"
#include "guest_memory.h"
#include <assert.h>
#include <stdio.h>

enum { GUEST_BASE=0x1000u, GUEST_SIZE=0x1000u, STACK_VA=0x1300u };
static void prepare(StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory,
                    uint32_t source, uint32_t destination)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory=memory;
    cpu->eip=UINT32_C(0x0045B110);
    cpu->eax=UINT32_C(0xAABBCCDD);
    cpu->ebp=UINT32_C(0x11111111);
    cpu->esi=UINT32_C(0x22222222);
    cpu->edi=UINT32_C(0x33333333);
    cpu->esp=STACK_VA;
    assert(stronghold_guest_write32(memory,STACK_VA,UINT32_C(0x00401234)));
    assert(stronghold_guest_write32(memory,STACK_VA+4u,source));
    assert(stronghold_guest_write32(memory,STACK_VA+8u,destination));
}
int main(void)
{
    uint8_t arena[GUEST_SIZE]={0};
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    uint8_t byte=0u;
    assert(stronghold_guest_memory_init(&memory,arena,GUEST_BASE,sizeof(arena)));

    /* Copy stops before period; saved nonvolatile registers are restored. */
    prepare(&cpu,&memory,0x1100u,0x1200u);
    assert(stronghold_guest_write8(&memory,0x1100u,'A'));
    assert(stronghold_guest_write8(&memory,0x1101u,'B'));
    assert(stronghold_guest_write8(&memory,0x1102u,'C'));
    assert(stronghold_guest_write8(&memory,0x1103u,'.'));
    assert(stronghold_guest_write8(&memory,0x1104u,'D'));
    for(uint32_t i=0u;i<8u;++i)assert(stronghold_guest_write8(&memory,0x1200u+i,0xCCu));
    stronghold_hd_lift_0045B110(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==UINT32_C(0xAABBCC2E));
    assert(cpu.ebp==UINT32_C(0x11111111) && cpu.esi==UINT32_C(0x22222222));
    assert(cpu.edi==UINT32_C(0x33333333) && cpu.esp==STACK_VA+12u);
    assert(cpu.eip==UINT32_C(0x00401234));
    assert(cpu.cf==0u && cpu.pf==1u && cpu.af==0u && cpu.zf==1u && cpu.sf==0u && cpu.of==0u);
    assert(stronghold_guest_read8(&memory,0x1200u,&byte)&&byte=='A');
    assert(stronghold_guest_read8(&memory,0x1201u,&byte)&&byte=='B');
    assert(stronghold_guest_read8(&memory,0x1202u,&byte)&&byte=='C');
    assert(stronghold_guest_read8(&memory,0x1203u,&byte)&&byte==0xCCu);

    /* Copy stops before NUL as well. */
    prepare(&cpu,&memory,0x1120u,0x1220u);
    assert(stronghold_guest_write8(&memory,0x1120u,'X'));
    assert(stronghold_guest_write8(&memory,0x1121u,'Y'));
    assert(stronghold_guest_write8(&memory,0x1122u,0u));
    assert(stronghold_guest_write8(&memory,0x1222u,0xCCu));
    stronghold_hd_lift_0045B110(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==UINT32_C(0xAABBCC00));
    assert(cpu.eip==UINT32_C(0x00401234) && cpu.esp==STACK_VA+12u);
    assert(cpu.cf==0u && cpu.pf==1u && cpu.af==0u && cpu.zf==1u && cpu.sf==0u && cpu.of==0u);
    assert(stronghold_guest_read8(&memory,0x1220u,&byte)&&byte=='X');
    assert(stronghold_guest_read8(&memory,0x1221u,&byte)&&byte=='Y');
    assert(stronghold_guest_read8(&memory,0x1222u,&byte)&&byte==0xCCu);

    /* Source reaches the end of guest memory after one successful byte. */
    prepare(&cpu,&memory,0x1FFFu,0x1400u);
    assert(stronghold_guest_write8(&memory,0x1FFFu,'Q'));
    stronghold_hd_lift_0045B110(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045B11B) && cpu.esi==0x2000u && cpu.edi==0x1401u);
    assert(cpu.esp==STACK_VA-12u && cpu.eax==UINT32_C(0xAABBCC51));
    assert(stronghold_guest_read8(&memory,0x1400u,&byte)&&byte=='Q');

    /* Destination write faults after AL has been loaded and compared. */
    prepare(&cpu,&memory,0x1500u,0x2000u);
    assert(stronghold_guest_write8(&memory,0x1500u,'Z'));
    stronghold_hd_lift_0045B110(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045B125) && cpu.esi==0x1500u && cpu.edi==0x2000u);
    assert(cpu.esp==STACK_VA-12u && cpu.eax==UINT32_C(0xAABBCC5A));

    /* PUSH EBP fails atomically below the guest mapping base. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory=&memory; cpu.eip=UINT32_C(0x0045B110);
    cpu.ebp=UINT32_C(0x11223344); cpu.esp=GUEST_BASE;
    assert(stronghold_guest_write32(&memory,GUEST_BASE,UINT32_C(0x00401234)));
    assert(stronghold_guest_write32(&memory,GUEST_BASE+4u,0x1100u));
    assert(stronghold_guest_write32(&memory,GUEST_BASE+8u,0x1200u));
    stronghold_hd_lift_0045B110(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045B110) && cpu.esp==GUEST_BASE);
    assert(cpu.ebp==UINT32_C(0x11223344));
    puts("stronghold_hd_lift_0045B110: PASS");
    return 0;
}
