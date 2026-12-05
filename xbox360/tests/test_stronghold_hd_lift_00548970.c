#include "stronghold_hd_lifts.h"
#include "guest_memory.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { BASE=0x1000u, SIZE=0x1000u, STACK=0x1800u };
static void put_string(StrongholdGuestMemory *m,uint32_t va,const char *s)
{
    size_t i=0u;
    do {
        assert(stronghold_guest_write8(m,va+(uint32_t)i,(uint8_t)s[i]));
    } while(s[i++]!='\0');
}
static void prepare(StrongholdX86CpuState *cpu,StrongholdGuestMemory *m,
                    uint32_t string_va,uint8_t target)
{
    stronghold_x86_cpu_reset(cpu);
    cpu->memory=m;
    cpu->eip=UINT32_C(0x00548970);
    cpu->ebp=UINT32_C(0x11111111);
    cpu->edi=UINT32_C(0x22222222);
    cpu->esp=STACK;
    assert(stronghold_guest_write32(m,STACK,UINT32_C(0x00407890)));
    assert(stronghold_guest_write32(m,STACK+4u,string_va));
    assert(stronghold_guest_write32(m,STACK+8u,target));
}
int main(void)
{
    uint8_t arena[SIZE]={0};
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    assert(stronghold_guest_memory_init(&memory,arena,BASE,sizeof(arena)));

    /* Reverse search returns the last slash, not the first. */
    prepare(&cpu,&memory,0x1100u,'/');
    put_string(&memory,0x1100u,"a/b/c");
    stronghold_hd_lift_00548970(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==0x1103u);
    assert(cpu.ebp==UINT32_C(0x11111111));
    assert(cpu.edi==UINT32_C(0x22222222));
    assert(cpu.esp==STACK+4u && cpu.eip==UINT32_C(0x00407890));
    assert((stronghold_x86_eflags_pack(&cpu)&STRONGHOLD_X86_DF)==0u);
    assert(cpu.zf==1u);

    /* Missing target returns NULL and still clears DF. */
    prepare(&cpu,&memory,0x1140u,'z');
    put_string(&memory,0x1140u,"castle");
    stronghold_hd_lift_00548970(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==0u);
    assert(cpu.ebp==UINT32_C(0x11111111));
    assert(cpu.edi==UINT32_C(0x22222222));
    assert(cpu.esp==STACK+4u && cpu.eip==UINT32_C(0x00407890));
    assert((stronghold_x86_eflags_pack(&cpu)&STRONGHOLD_X86_DF)==0u);

    /* Searching for NUL returns the string terminator address. */
    prepare(&cpu,&memory,0x1180u,0u);
    put_string(&memory,0x1180u,"abc");
    stronghold_hd_lift_00548970(&cpu);
    assert(cpu.exception_code==0u && cpu.eax==0x1183u);
    assert(cpu.esp==STACK+4u && cpu.eip==UINT32_C(0x00407890));
    assert((stronghold_x86_eflags_pack(&cpu)&STRONGHOLD_X86_DF)==0u);

    /* Missing NUL faults in the first REPNE SCASB with precise restart state. */
    prepare(&cpu,&memory,0x1FFFu,'x');
    assert(stronghold_guest_write8(&memory,0x1FFFu,'A'));
    stronghold_hd_lift_00548970(&cpu);
    assert(cpu.exception_code==UINT32_C(0xC0000005));
    assert(cpu.eip==UINT32_C(0x0054897C));
    assert(cpu.ecx==UINT32_C(0xFFFFFFFE));
    assert(cpu.edi==0x2000u);
    assert(cpu.esp==STACK-8u && cpu.ebp==STACK-4u);
    assert((stronghold_x86_eflags_pack(&cpu)&STRONGHOLD_X86_DF)==0u);

    puts("stronghold_hd_lift_00548970: PASS");
    return 0;
}
