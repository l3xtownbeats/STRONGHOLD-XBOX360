#include "stronghold_hd_leaf_0054AAC5.h"

#include "recomp_pcrecomp_abi_guestmem.h"
#include "recomp_call.h"

/* Resolve an x86 frame-relative dword without exposing a guest VA as a host
 * pointer. The pcrecomp ABI helpers report faults through exception_code. */
static bool read_frame_dword(CPU *cpu, uint32_t displacement, uint32_t *value)
{
    const uint32_t address =
        stronghold_pcrecomp_va_add(cpu, cpu->ebp, displacement);
    if (cpu->exception_code != 0u)
        return false;
    *value = rd32(cpu, address);
    return cpu->exception_code == 0u;
}

static void return_from_leaf(CPU *cpu)
{
    const uint32_t saved_ebp = pop32(cpu);
    if (cpu->exception_code != 0u)
        return;
    cpu->ebp = saved_ebp;
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        stronghold_pcrecomp_fault(cpu);
}

/*
 * Exact input:
 *   Stronghold.exe, 2,787,616 bytes
 *   SHA-256 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0
 *
 * VA 0x0054AAC5, 53 bytes. This is a manual, instruction-by-instruction
 * integer-only translation of the objdump listing, kept outside STRONGHOLD_SOURCES.
 * The function compares UTF-16 code units up to the caller's count, mutating
 * [ESP+12] exactly as the original DEC [EBP+16] does. It is not yet a
 * pcrecomp-generated translation or a verified function-boundary catalogue.
 */
void stronghold_hd_leaf_0054AAC5(CPU *cpu)
{
    uint32_t count_address;
    uint32_t count;
    uint16_t right_character;

    if (cpu == NULL || cpu->memory == NULL) {
        stronghold_pcrecomp_fault(cpu);
        return;
    }
    if (cpu->exception_code != 0u)
        return;

    /* push ebp; mov ebp, esp */
    push32(cpu, cpu->ebp);
    if (cpu->exception_code != 0u)
        return;
    cpu->ebp = cpu->esp;

    count_address = stronghold_pcrecomp_va_add(cpu, cpu->ebp, 16u);
    if (cpu->exception_code != 0u)
        return;
    count = rd32(cpu, count_address);
    if (cpu->exception_code != 0u)
        return;

    /* cmp dword ptr [ebp+10h], 0 */
    (void)stronghold_x86_sub32(cpu, count, 0u);
    if (cpu->zf != 0u) {
        /* xor eax, eax; pop ebp; ret */
        cpu->eax = stronghold_x86_logic32(cpu, 0u);
        return_from_leaf(cpu);
        return;
    }

    /* mov edx, [ebp+0Ch]; mov ecx, [ebp+08h] */
    if (!read_frame_dword(cpu, 12u, &cpu->edx) ||
        !read_frame_dword(cpu, 8u, &cpu->ecx))
        return;

    for (;;) {
        /* dec dword ptr [ebp+10h] */
        count = rd32(cpu, count_address);
        if (cpu->exception_code != 0u)
            return;
        count = stronghold_x86_dec32(cpu, count);
        wr32(cpu, count_address, count);
        if (cpu->exception_code != 0u)
            return;
        if (cpu->zf != 0u)
            break;

        /* movzx eax, word ptr [ecx]; test ax, ax */
        cpu->eax = rd16(cpu, cpu->ecx);
        if (cpu->exception_code != 0u)
            return;
        (void)flags_logicz(cpu, cpu->eax, 2);
        if (cpu->zf != 0u)
            break;

        /* cmp ax, word ptr [edx] */
        right_character = rd16(cpu, cpu->edx);
        if (cpu->exception_code != 0u)
            return;
        (void)flags_sub(cpu, cpu->eax, right_character, 2);
        if (cpu->exception_code != 0u)
            return;
        if (cpu->zf == 0u)
            break;

        /* inc ecx; inc ecx; inc edx; inc edx; jmp loop */
        cpu->ecx = stronghold_x86_inc32(cpu, cpu->ecx);
        cpu->ecx = stronghold_x86_inc32(cpu, cpu->ecx);
        cpu->edx = stronghold_x86_inc32(cpu, cpu->edx);
        cpu->edx = stronghold_x86_inc32(cpu, cpu->edx);
    }

    /* movzx eax, word ptr [ecx]; movzx ecx, word ptr [edx]; sub eax, ecx */
    cpu->eax = rd16(cpu, cpu->ecx);
    if (cpu->exception_code != 0u)
        return;
    cpu->ecx = rd16(cpu, cpu->edx);
    if (cpu->exception_code != 0u)
        return;
    cpu->eax = stronghold_x86_sub32(cpu, cpu->eax, cpu->ecx);

    /* pop ebp; ret */
    return_from_leaf(cpu);
}
