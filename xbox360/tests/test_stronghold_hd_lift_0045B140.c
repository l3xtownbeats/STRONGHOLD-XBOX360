#include "stronghold_hd_lifts.h"
#include "guest_memory.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { GUEST_BASE=0x1000u, GUEST_SIZE=0x2000u, STACK_VA=0x1C00u };
static void put_string(StrongholdGuestMemory *m,uint32_t va,const char *s)
{
    size_t i=0u;
    do {
        assert(stronghold_guest_write8(m,va+(uint32_t)i,(uint8_t)s[i]));
    } while(s[i++]!='\0');
}
static void expect_string(StrongholdGuestMemory *m,uint32_t va,const char *s)
{
    size_t i=0u;
    uint8_t c=0u;
    do {
        assert(stronghold_guest_read8(m,va+(uint32_t)i,&c));
        assert(c==(uint8_t)s[i]);
    } while(s[i++]!='\0');
}
static void prepare(StrongholdX86CpuState *cpu,StrongholdGuestMemory *m,
                    uint32_t first,uint32_t destination,uint32_t extension)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory=m;
    cpu->eip=UINT32_C(0x0045B140);
    cpu->eax=UINT32_C(0xAABBCCDD);
    cpu->ebp=UINT32_C(0x11111111);
    cpu->esi=UINT32_C(0x22222222);
    cpu->edi=UINT32_C(0x33333333);
    cpu->esp=STACK_VA;
    assert(stronghold_guest_write32(m,STACK_VA,UINT32_C(0x00405678)));
    assert(stronghold_guest_write32(m,STACK_VA+4u,first));
    assert(stronghold_guest_write32(m,STACK_VA+8u,destination));
    assert(stronghold_guest_write32(m,STACK_VA+12u,extension));
}
int main(void)
{
    uint8_t arena[GUEST_SIZE]={0};
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    uint8_t byte=0u;
    assert(stronghold_guest_memory_init(&memory,arena,GUEST_BASE,sizeof(arena)));

    /* Ordinary extension append and stdcall restoration. */
    prepare(&cpu,&memory,0x1100u,0x1800u,0x1200u);
    put_string(&memory,0x1100u,"castle");
    put_string(&memory,0x1200u,"dat");
    stronghold_hd_lift_0045B140(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==UINT32_C(0xAABBCC00));
    assert(cpu.ebp==UINT32_C(0x11111111));
    assert(cpu.esi==UINT32_C(0x22222222) && cpu.edi==UINT32_C(0x33333333));
    assert(cpu.esp==STACK_VA+16u && cpu.eip==UINT32_C(0x00405678));
    assert(cpu.cf==0u && cpu.pf==1u && cpu.af==0u && cpu.zf==1u && cpu.sf==0u && cpu.of==0u);
    expect_string(&memory,0x1800u,"castle.dat");

    /* Existing period truncates the first component before appending. */
    prepare(&cpu,&memory,0x1140u,0x1840u,0x1240u);
    put_string(&memory,0x1140u,"map.old");
    put_string(&memory,0x1240u,"sav");
    stronghold_hd_lift_0045B140(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==UINT32_C(0xAABBCC00));
    assert(cpu.esp==STACK_VA+16u && cpu.eip==UINT32_C(0x00405678));
    expect_string(&memory,0x1840u,"map.sav");

    /* First source faults after one copied byte; partial output is retained. */
    prepare(&cpu,&memory,0x2FFFu,0x1900u,0x1250u);
    assert(stronghold_guest_write8(&memory,0x2FFFu,'Q'));
    stronghold_hd_lift_0045B140(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045B14B));
    assert(cpu.esi==0x3000u && cpu.edi==0x1901u);
    assert(cpu.esp==STACK_VA-12u && cpu.eax==UINT32_C(0xAABBCC51));
    assert(stronghold_guest_read8(&memory,0x1900u,&byte)&&byte=='Q');

    /* Extension source faults after the period and one extension byte commit. */
    prepare(&cpu,&memory,0x1160u,0x1A00u,0x2FFFu);
    assert(stronghold_guest_write8(&memory,0x1160u,0u));
    assert(stronghold_guest_write8(&memory,0x2FFFu,'X'));
    stronghold_hd_lift_0045B140(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045B169));
    assert(cpu.esi==0x3000u && cpu.edi==0x1A02u);
    assert(cpu.esp==STACK_VA-12u && cpu.eax==UINT32_C(0xAABBCC58));
    assert(stronghold_guest_read8(&memory,0x1A00u,&byte)&&byte=='.');
    assert(stronghold_guest_read8(&memory,0x1A01u,&byte)&&byte=='X');

    /* The literal-period write is independently faultable. */
    prepare(&cpu,&memory,0x1180u,0x3000u,0x1280u);
    assert(stronghold_guest_write8(&memory,0x1180u,0u));
    stronghold_hd_lift_0045B140(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045B161));
    assert(cpu.eax==UINT32_C(0xAABBCC2E));
    assert(cpu.edi==0x3000u && cpu.esp==STACK_VA-12u);

    /* Initial PUSH EBP fails atomically below the guest mapping. */
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory=&memory; cpu.eip=UINT32_C(0x0045B140);
    cpu.ebp=UINT32_C(0x11223344); cpu.esp=GUEST_BASE;
    assert(stronghold_guest_write32(&memory,GUEST_BASE,UINT32_C(0x00405678)));
    assert(stronghold_guest_write32(&memory,GUEST_BASE+4u,0x1100u));
    assert(stronghold_guest_write32(&memory,GUEST_BASE+8u,0x1800u));
    assert(stronghold_guest_write32(&memory,GUEST_BASE+12u,0x1200u));
    stronghold_hd_lift_0045B140(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0045B140) && cpu.esp==GUEST_BASE);
    assert(cpu.ebp==UINT32_C(0x11223344));

    puts("stronghold_hd_lift_0045B140: PASS");
    return 0;
}
