#include "stronghold_hd_lifts.h"

#include "recomp_call.h"

/* Stronghold HD Stronghold.exe, SHA-256:
 * 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0
 *
 * VA 0x0045A3D0:
 *   8B C1    mov eax, ecx
 *   C3       ret
 *
 * This leaf is directly called from eight verified call sites in the same
 * executable. MOV does not modify EFLAGS; RET consumes one guest stack dword.
 */
void stronghold_hd_lift_0045A3D0(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return;

    cpu->gpr[STRONGHOLD_X86_EAX] = cpu->gpr[STRONGHOLD_X86_ECX];
    if (cpu->memory == NULL ||
        !stronghold_x86_ret32(cpu, cpu->memory, 0u)) {
        cpu->exception_code = UINT32_C(0xC0000005); /* STATUS_ACCESS_VIOLATION */
    }
}
