#include "stronghold_hd_lifts.h"
#include "guest_memory.h"
#include <assert.h>
#include <stdio.h>

enum { BASE=0x1000u, SIZE=0x1000u, STACK=0x1800u };
static void put_wstr(StrongholdGuestMemory *m,uint32_t va,const uint16_t *s)
{
    size_t i=0u;
    do {
        assert(stronghold_guest_write16(m,va+(uint32_t)(i*2u),s[i]));
    } while(s[i++]!=0u);
}
static void prepare(StrongholdX86CpuState *cpu,StrongholdGuestMemory *m,
                    uint32_t left,uint32_t right,uint32_t count)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory=m;
    cpu->eip=UINT32_C(0x0054AAC5);
    cpu->eax=UINT32_C(0xDEADBEEF);
    cpu->ebp=UINT32_C(0x11223344);
    cpu->esp=STACK;
    assert(stronghold_guest_write32(m,STACK,UINT32_C(0x00401234)));
    assert(stronghold_guest_write32(m,STACK+4u,left));
    assert(stronghold_guest_write32(m,STACK+8u,right));
    assert(stronghold_guest_write32(m,STACK+12u,count));
}
int main(void)
{
    uint8_t arena[SIZE]={0};
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    uint32_t count=0u;
    uint16_t value=0u;
    static const uint16_t left_diff[]={ 'a','b','C',0 };
    static const uint16_t right_diff[]={ 'a','b','D',0 };
    static const uint16_t equal[]={ 'f','o','x',0 };

    assert(stronghold_guest_memory_init(&memory,arena,BASE,sizeof(arena)));

    /* Two equal UTF-16 units, then the final subtraction returns -1. */
    prepare(&cpu,&memory,0x1100u,0x1200u,3u);
    put_wstr(&memory,0x1100u,left_diff);
    put_wstr(&memory,0x1200u,right_diff);
    stronghold_hd_lift_0054AAC5(&cpu);
    assert(cpu.exception_code==0u);
    assert(cpu.eax==UINT32_MAX);
    assert(cpu.ebp==UINT32_C(0x11223344));
    assert(cpu.ecx==0x44u && cpu.edx==0x1204u);
    assert(cpu.esp==STACK+4u && cpu.eip==UINT32_C(0x00401234));
    assert(stronghold_guest_read32(&memory,STACK+12u,&count) && count==0u);
    assert(cpu.cf==1u && cpu.pf==1u && cpu.af==1u);
    assert(cpu.zf==0u && cpu.sf==1u && cpu.of==0u);

    /* Equal strings terminate at NUL; final SUB sets ZF and the count is zero. */
    prepare(&cpu,&memory,0x1300u,0x1400u,4u);
    put_wstr(&memory,0x1300u,equal);
    put_wstr(&memory,0x1400u,equal);
    stronghold_hd_lift_0054AAC5(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==0u);
    assert(cpu.ebp==UINT32_C(0x11223344));
    assert(cpu.esp==STACK+4u && cpu.eip==UINT32_C(0x00401234));
    assert(stronghold_guest_read32(&memory,STACK+12u,&count) && count==0u);
    assert(cpu.cf==0u && cpu.pf==1u && cpu.af==0u);
    assert(cpu.zf==1u && cpu.sf==0u && cpu.of==0u);

    /* Zero count returns zero without dereferencing either guest pointer. */
    prepare(&cpu,&memory,0x3000u,0x3000u,0u);
    stronghold_hd_lift_0054AAC5(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==0u);
    assert(cpu.ebp==UINT32_C(0x11223344));
    assert(cpu.esp==STACK+4u && cpu.eip==UINT32_C(0x00401234));

    /* First UTF-16 read faults after the guest count decrement commits. */
    prepare(&cpu,&memory,0x3000u,0x1200u,2u);
    stronghold_hd_lift_0054AAC5(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0054AADD));
    assert(cpu.eax==UINT32_C(0xDEADBEEF));
    assert(cpu.ecx==0x3000u && cpu.edx==0x1200u);
    assert(cpu.esp==STACK-4u && cpu.ebp==STACK-4u);
    assert(stronghold_guest_read32(&memory,STACK+12u,&count) && count==1u);

    /* Second operand read faults after EAX receives the first UTF-16 unit. */
    prepare(&cpu,&memory,0x1500u,0x3000u,2u);
    assert(stronghold_guest_write16(&memory,0x1500u,'A'));
    stronghold_hd_lift_0054AAC5(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0054AAE5));
    assert(cpu.eax==(uint32_t)'A');
    assert(cpu.ecx==0x1500u && cpu.edx==0x3000u);
    assert(stronghold_guest_read32(&memory,STACK+12u,&count) && count==1u);

    /* Count exhaustion branches directly to the final left-word load. */
    prepare(&cpu,&memory,0x3000u,0x1200u,1u);
    stronghold_hd_lift_0054AAC5(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0054AAF0));
    assert(stronghold_guest_read32(&memory,STACK+12u,&count) && count==0u);

    puts("stronghold_hd_lift_0054AAC5: PASS");
    return 0;
}
