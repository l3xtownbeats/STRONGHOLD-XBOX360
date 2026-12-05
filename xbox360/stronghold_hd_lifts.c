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
    cpu->eip = UINT32_C(0x0045A3D2); /* RET */
    if (cpu->memory == NULL ||
        !stronghold_x86_ret32(cpu, cpu->memory, 0u)) {
        cpu->exception_code = UINT32_C(0xC0000005); /* STATUS_ACCESS_VIOLATION */
    }
}

/* Stronghold HD VA 0x0045A5E0: 8B 01 C3 (mov eax, [ecx]; ret).
 * The direct-call inventory of this exact EXE found 19 call sites. */
void stronghold_hd_lift_0045A5E0(StrongholdX86CpuState *cpu)
{
    uint32_t value = 0u;
    if (cpu == NULL)
        return;

    if (cpu->memory == NULL ||
        !stronghold_guest_read32(cpu->memory,
                                 cpu->gpr[STRONGHOLD_X86_ECX], &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = value;
    cpu->eip = UINT32_C(0x0045A5E2); /* RET */
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

/* Stronghold HD VA 0x0045A5F0:
 * 8B 44 24 04  mov eax, [esp+4]
 * 01 01        add [ecx], eax
 * C2 04 00     ret 4
 * Direct-call inventory: three call sites in the exact pinned HD executable.
 */
void stronghold_hd_lift_0045A5F0(StrongholdX86CpuState *cpu)
{
    uint32_t argument = 0u;
    uint32_t old_value = 0u;
    uint32_t old_flags = 0u;
    uint32_t result = 0u;
    uint32_t esp = 0u;

    if (cpu == NULL)
        return;
    cpu->eip = UINT32_C(0x0045A5F0); /* MOV EAX, [ESP+4] */
    if (cpu->memory == NULL)
    {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EAX, [ESP+4] */
    esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (esp > UINT32_MAX - 4u ||
        !stronghold_guest_read32(cpu->memory, esp + 4u, &argument)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = argument;

    /* ADD DWORD PTR [ECX], EAX */
    cpu->eip = UINT32_C(0x0045A5F4);
    if (!stronghold_guest_read32(cpu->memory,
                                 cpu->gpr[STRONGHOLD_X86_ECX], &old_value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    old_flags = stronghold_x86_eflags_pack(cpu);
    result = stronghold_x86_add32(cpu, old_value, argument);
    if (!stronghold_guest_write32(cpu->memory,
                                  cpu->gpr[STRONGHOLD_X86_ECX], result)) {
        stronghold_x86_eflags_unpack(cpu, old_flags);
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* RET 4 */
    cpu->eip = UINT32_C(0x0045A5F6);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

/* Stronghold HD VA 0x00459F10:
 * MOV EAX,[ESP+4]; IMUL EAX,EAX,250; LEA EAX,[EAX+ECX+0x150]; RET 4.
 * The pinned HD executable contains 40 direct CALL sites to this leaf.
 */
void stronghold_hd_lift_00459F10(StrongholdX86CpuState *cpu)
{
    uint32_t argument = 0u;
    uint32_t esp = 0u;
    uint32_t old_flags = 0u;
    int64_t signed_argument = 0;
    int64_t product = 0;
    uint32_t result = 0u;
    bool overflow = false;

    if (cpu == NULL)
        return;
    if (cpu->memory == NULL) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EAX, [ESP+4] */
    esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (esp > UINT32_MAX - 4u ||
        !stronghold_guest_read32(cpu->memory, esp + 4u, &argument)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = argument;

    cpu->eip = UINT32_C(0x00459F14); /* IMUL EAX,EAX,250 */
    /* IMUL EAX,EAX,250: CF/OF report signed truncation; other arithmetic
     * flags are architecturally undefined and are preserved deterministically. */
    signed_argument = argument <= UINT32_C(0x7FFFFFFF)
        ? (int64_t)argument
        : (int64_t)argument - INT64_C(0x100000000);
    product = signed_argument * INT64_C(250);
    result = (uint32_t)(uint64_t)product;
    overflow = product < INT32_MIN || product > INT32_MAX;
    old_flags = stronghold_x86_eflags_pack(cpu);
    old_flags &= ~(STRONGHOLD_X86_CF | STRONGHOLD_X86_OF);
    if (overflow)
        old_flags |= STRONGHOLD_X86_CF | STRONGHOLD_X86_OF;
    stronghold_x86_eflags_unpack(cpu, old_flags);

    /* LEA EAX,[EAX+ECX+0x150] does not change EFLAGS. */
    cpu->eip = UINT32_C(0x00459F1A);
    result += cpu->gpr[STRONGHOLD_X86_ECX] + UINT32_C(0x150);
    cpu->gpr[STRONGHOLD_X86_EAX] = result;

    /* RET 4 */
    cpu->eip = UINT32_C(0x00459F21);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

/* Stronghold HD VA 0x0045A000:
 * MOV EAX,[ECX]; MOV EDX,[ECX+EAX*4+0x90];
 * MOV [ECX+EAX*4+0xD0],EDX; RET.
 * The pinned HD executable contains six direct CALL sites.
 */
void stronghold_hd_lift_0045A000(StrongholdX86CpuState *cpu)
{
    uint32_t index = 0u;
    uint32_t source_va = 0u;
    uint32_t destination_va = 0u;
    uint32_t value = 0u;

    if (cpu == NULL)
        return;
    cpu->eip = UINT32_C(0x0045A000); /* MOV EAX,[ECX] */
    if (cpu->memory == NULL ||
        !stronghold_guest_read32(cpu->memory,
                                 cpu->gpr[STRONGHOLD_X86_ECX], &index)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = index;

    /* MOV EDX,[ECX+EAX*4+0x90] */
    cpu->eip = UINT32_C(0x0045A002);
    /* x86 effective-address arithmetic wraps modulo 2^32. */
    source_va = cpu->gpr[STRONGHOLD_X86_ECX] + index * 4u +
                UINT32_C(0x90);
    if (!stronghold_guest_read32(cpu->memory, source_va, &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDX] = value;

    destination_va = cpu->gpr[STRONGHOLD_X86_ECX] + index * 4u +
                     UINT32_C(0xD0);
    cpu->eip = UINT32_C(0x0045A009); /* MOV [ECX+EAX*4+0xD0],EDX */
    if (!stronghold_guest_write32(cpu->memory, destination_va, value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    cpu->eip = UINT32_C(0x0045A010); /* RET */
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

/* Stronghold HD VA 0x00401040:
 * MOV EAX,[ESP+8]; LEA EAX,[EAX+EAX*2+0x621C9];
 * MOV EAX,[ECX+EAX*4]; ADD EAX,[ESP+4]; RET 8.
 * The pinned HD executable contains seven direct CALL sites.
 */
void stronghold_hd_lift_00401040(StrongholdX86CpuState *cpu)
{
    uint32_t esp = 0u;
    uint32_t second_argument = 0u;
    uint32_t first_argument = 0u;
    uint32_t index = 0u;
    uint32_t element_va = 0u;
    uint32_t value = 0u;

    if (cpu == NULL)
        return;
    cpu->eip = UINT32_C(0x00401040); /* MOV EAX,[ESP+8] */
    if (cpu->memory == NULL) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    esp = cpu->gpr[STRONGHOLD_X86_ESP]; /* MOV EAX,[ESP+8] */

    /* MOV EAX,[ESP+8] */
    if ((uint64_t)esp + 8u > UINT32_MAX ||
        !stronghold_guest_read32(cpu->memory, esp + 8u,
                                 &second_argument)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = second_argument;

    /* LEA EAX,[EAX+EAX*2+0x621C9], with 32-bit wrapping. */
    cpu->eip = UINT32_C(0x00401044);
    index = second_argument * 3u + UINT32_C(0x621C9);
    cpu->gpr[STRONGHOLD_X86_EAX] = index;

    /* MOV EAX,[ECX+EAX*4] */
    cpu->eip = UINT32_C(0x0040104B);
    element_va = cpu->gpr[STRONGHOLD_X86_ECX] + index * 4u;
    if (!stronghold_guest_read32(cpu->memory, element_va, &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = value;

    /* ADD EAX,[ESP+4] */
    cpu->eip = UINT32_C(0x0040104E);
    if ((uint64_t)esp + 4u > UINT32_MAX ||
        !stronghold_guest_read32(cpu->memory, esp + 4u,
                                 &first_argument)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] =
        stronghold_x86_add32(cpu, value, first_argument);

    /* RET 8 */
    cpu->eip = UINT32_C(0x00401052);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 8u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

 
/* Stronghold HD VA 0x0045B110:
 * push ebp; mov ebp,esp; push esi; push edi;
 * mov edi,[ebp+0xc]; mov esi,[ebp+8];
 * loop: mov al,[esi]; cmp al,'.'; je done; cmp al,0; je done;
 * mov [edi],al; add esi,1; add edi,1; jmp loop;
 * done: pop edi; pop esi; pop ebp; ret 8.
 * One direct CALL site in the pinned HD executable (0x00464DEA).
 */
static bool stronghold_x86_even_parity8(uint8_t value)
{
    value ^= (uint8_t)(value >> 4);
    value &= 0x0Fu;
    return ((UINT32_C(0x6996) >> value) & 1u) == 0u;
}

static void stronghold_x86_cmp8(StrongholdX86CpuState *cpu,
                                uint8_t left, uint8_t right)
{
    const uint8_t result = (uint8_t)(left - right);
    uint32_t flags = stronghold_x86_eflags_pack(cpu);
    const uint32_t mask = STRONGHOLD_X86_CF | STRONGHOLD_X86_PF |
        STRONGHOLD_X86_AF | STRONGHOLD_X86_ZF |
        STRONGHOLD_X86_SF | STRONGHOLD_X86_OF;

    flags &= ~mask;
    if (left < right)
        flags |= STRONGHOLD_X86_CF;
    if (stronghold_x86_even_parity8(result))
        flags |= STRONGHOLD_X86_PF;
    if (((left ^ right ^ result) & 0x10u) != 0u)
        flags |= STRONGHOLD_X86_AF;
    if (result == 0u)
        flags |= STRONGHOLD_X86_ZF;
    if ((result & 0x80u) != 0u)
        flags |= STRONGHOLD_X86_SF;
    if ((((left ^ right) & (left ^ result)) & 0x80u) != 0u)
        flags |= STRONGHOLD_X86_OF;
    stronghold_x86_eflags_unpack(cpu, flags);
}

void stronghold_hd_lift_0045B110(StrongholdX86CpuState *cpu)
{
    uint32_t value = 0u;
    uint8_t al = 0u;

    if (cpu == NULL)
        return;

    /* PUSH EBP */
    cpu->eip = UINT32_C(0x0045B110);
    if (cpu->memory == NULL ||
        !stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EBP,ESP; PUSH ESI; PUSH EDI */
    cpu->eip = UINT32_C(0x0045B111);
    cpu->gpr[STRONGHOLD_X86_EBP] = cpu->gpr[STRONGHOLD_X86_ESP];
    cpu->eip = UINT32_C(0x0045B113);
    if (!stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_ESI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B114);
    if (!stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EDI,[EBP+0xC]; MOV ESI,[EBP+8] */
    cpu->eip = UINT32_C(0x0045B115);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] + 0x0Cu, &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDI] = value;

    cpu->eip = UINT32_C(0x0045B118);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] + 8u, &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_ESI] = value;

    for (;;) {
        /* MOV AL,[ESI] */
        cpu->eip = UINT32_C(0x0045B11B);
        if (!stronghold_guest_read8(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_ESI], &al)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->gpr[STRONGHOLD_X86_EAX] =
            (cpu->gpr[STRONGHOLD_X86_EAX] & UINT32_C(0xFFFFFF00)) |
            (uint32_t)al;

        /* CMP AL,'.'; JE done; CMP AL,0; JE done */
        cpu->eip = UINT32_C(0x0045B11D);
        stronghold_x86_cmp8(cpu, al, UINT8_C(0x2E));
        if (cpu->zf != 0u)
            break;

        cpu->eip = UINT32_C(0x0045B121);
        stronghold_x86_cmp8(cpu, al, 0u);
        if (cpu->zf != 0u)
            break;

        /* MOV [EDI],AL; ADD ESI,1; ADD EDI,1; JMP loop */
        cpu->eip = UINT32_C(0x0045B125);
        if (!stronghold_guest_write8(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_EDI], al)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->eip = UINT32_C(0x0045B127);
        cpu->gpr[STRONGHOLD_X86_ESI] = stronghold_x86_add32(
            cpu, cpu->gpr[STRONGHOLD_X86_ESI], 1u);
        cpu->eip = UINT32_C(0x0045B12A);
        cpu->gpr[STRONGHOLD_X86_EDI] = stronghold_x86_add32(
            cpu, cpu->gpr[STRONGHOLD_X86_EDI], 1u);
        cpu->eip = UINT32_C(0x0045B12D);
    }

    /* POP EDI; POP ESI; POP EBP; RET 8 */
    cpu->eip = UINT32_C(0x0045B12F);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B130);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_ESI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B131);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B132);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 8u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

 
/* Stronghold HD VA 0x0045B140:
 * copy source[0..'.'/NUL) to destination, write '.', then append the
 * third-argument string including its terminating NUL. The exact HD image
 * contains three direct CALL sites to this 61-byte function.
 */
void stronghold_hd_lift_0045B140(StrongholdX86CpuState *cpu)
{
    uint32_t value = 0u;
    uint8_t al = 0u;

    if (cpu == NULL)
        return;

    /* PUSH EBP; MOV EBP,ESP; PUSH ESI; PUSH EDI */
    cpu->eip = UINT32_C(0x0045B140);
    if (cpu->memory == NULL ||
        !stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B141);
    cpu->gpr[STRONGHOLD_X86_EBP] = cpu->gpr[STRONGHOLD_X86_ESP];
    cpu->eip = UINT32_C(0x0045B143);
    if (!stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_ESI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B144);
    if (!stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EDI,[EBP+0xC]; MOV ESI,[EBP+8] */
    cpu->eip = UINT32_C(0x0045B145);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] + 0x0Cu, &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDI] = value;
    cpu->eip = UINT32_C(0x0045B148);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] + 8u, &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_ESI] = value;

    /* Copy the first component up to, but not including, '.' or NUL. */
    for (;;) {
        cpu->eip = UINT32_C(0x0045B14B);
        if (!stronghold_guest_read8(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_ESI], &al)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->gpr[STRONGHOLD_X86_EAX] =
            (cpu->gpr[STRONGHOLD_X86_EAX] & UINT32_C(0xFFFFFF00)) |
            (uint32_t)al;

        cpu->eip = UINT32_C(0x0045B14D);
        stronghold_x86_cmp8(cpu, al, UINT8_C(0x2E));
        if (cpu->zf != 0u)
            break;

        cpu->eip = UINT32_C(0x0045B151);
        stronghold_x86_cmp8(cpu, al, 0u);
        if (cpu->zf != 0u)
            break;

        cpu->eip = UINT32_C(0x0045B155);
        if (!stronghold_guest_write8(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_EDI], al)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->eip = UINT32_C(0x0045B157);
        cpu->gpr[STRONGHOLD_X86_ESI] = stronghold_x86_add32(
            cpu, cpu->gpr[STRONGHOLD_X86_ESI], 1u);
        cpu->eip = UINT32_C(0x0045B15A);
        cpu->gpr[STRONGHOLD_X86_EDI] = stronghold_x86_add32(
            cpu, cpu->gpr[STRONGHOLD_X86_EDI], 1u);
        cpu->eip = UINT32_C(0x0045B15D);
    }

    /* MOV AL,'.'; MOV [EDI],AL; ADD EDI,1; MOV ESI,[EBP+0x10] */
    cpu->eip = UINT32_C(0x0045B15F);
    cpu->gpr[STRONGHOLD_X86_EAX] =
        (cpu->gpr[STRONGHOLD_X86_EAX] & UINT32_C(0xFFFFFF00)) |
        UINT32_C(0x2E);
    al = UINT8_C(0x2E);
    cpu->eip = UINT32_C(0x0045B161);
    if (!stronghold_guest_write8(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EDI], al)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B163);
    cpu->gpr[STRONGHOLD_X86_EDI] = stronghold_x86_add32(
        cpu, cpu->gpr[STRONGHOLD_X86_EDI], 1u);
    cpu->eip = UINT32_C(0x0045B166);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] + 0x10u, &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_ESI] = value;

    /* Append the third-argument string, including its terminating NUL. */
    for (;;) {
        cpu->eip = UINT32_C(0x0045B169);
        if (!stronghold_guest_read8(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_ESI], &al)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->gpr[STRONGHOLD_X86_EAX] =
            (cpu->gpr[STRONGHOLD_X86_EAX] & UINT32_C(0xFFFFFF00)) |
            (uint32_t)al;

        cpu->eip = UINT32_C(0x0045B16B);
        if (!stronghold_guest_write8(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_EDI], al)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->eip = UINT32_C(0x0045B16D);
        stronghold_x86_cmp8(cpu, al, 0u);
        if (cpu->zf != 0u)
            break;

        cpu->eip = UINT32_C(0x0045B171);
        cpu->gpr[STRONGHOLD_X86_ESI] = stronghold_x86_add32(
            cpu, cpu->gpr[STRONGHOLD_X86_ESI], 1u);
        cpu->eip = UINT32_C(0x0045B174);
        cpu->gpr[STRONGHOLD_X86_EDI] = stronghold_x86_add32(
            cpu, cpu->gpr[STRONGHOLD_X86_EDI], 1u);
        cpu->eip = UINT32_C(0x0045B177);
    }

    /* POP EDI; POP ESI; POP EBP; RET 0xC */
    cpu->eip = UINT32_C(0x0045B179);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B17A);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_ESI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B17B);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045B17C);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 12u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

 
/* Stronghold HD VA 0x0054AAC5: bounded UTF-16 comparison. The count argument
 * at [EBP+0x10] is decremented in guest memory before each loop iteration,
 * matching the original instruction stream (cdecl; plain RET).
 */
static void stronghold_x86_cmp16(StrongholdX86CpuState *cpu,
                                 uint16_t left, uint16_t right)
{
    const uint16_t result = (uint16_t)(left - right);
    uint32_t flags = stronghold_x86_eflags_pack(cpu);
    const uint32_t mask = STRONGHOLD_X86_CF | STRONGHOLD_X86_PF |
        STRONGHOLD_X86_AF | STRONGHOLD_X86_ZF |
        STRONGHOLD_X86_SF | STRONGHOLD_X86_OF;

    flags &= ~mask;
    if (left < right)
        flags |= STRONGHOLD_X86_CF;
    if (stronghold_x86_even_parity8((uint8_t)result))
        flags |= STRONGHOLD_X86_PF;
    if (((left ^ right ^ result) & 0x10u) != 0u)
        flags |= STRONGHOLD_X86_AF;
    if (result == 0u)
        flags |= STRONGHOLD_X86_ZF;
    if ((result & 0x8000u) != 0u)
        flags |= STRONGHOLD_X86_SF;
    if ((((left ^ right) & (left ^ result)) & 0x8000u) != 0u)
        flags |= STRONGHOLD_X86_OF;
    stronghold_x86_eflags_unpack(cpu, flags);
}

static void stronghold_x86_test16(StrongholdX86CpuState *cpu,
                                  uint16_t value)
{
    uint32_t flags = stronghold_x86_eflags_pack(cpu);
    const uint32_t mask = STRONGHOLD_X86_CF | STRONGHOLD_X86_PF |
        STRONGHOLD_X86_ZF | STRONGHOLD_X86_SF | STRONGHOLD_X86_OF;

    /* TEST defines CF/OF/SF/ZF/PF; AF is architecturally undefined. */
    flags &= ~mask;
    if (stronghold_x86_even_parity8((uint8_t)value))
        flags |= STRONGHOLD_X86_PF;
    if (value == 0u)
        flags |= STRONGHOLD_X86_ZF;
    if ((value & 0x8000u) != 0u)
        flags |= STRONGHOLD_X86_SF;
    stronghold_x86_eflags_unpack(cpu, flags);
}

void stronghold_hd_lift_0054AAC5(StrongholdX86CpuState *cpu)
{
    uint32_t value32 = 0u;
    uint32_t count_va = 0u;
    uint16_t value16 = 0u;
    uint16_t left16 = 0u;
    uint16_t right16 = 0u;

    if (cpu == NULL)
        return;

    /* PUSH EBP; MOV EBP,ESP */
    cpu->eip = UINT32_C(0x0054AAC5);
    if (cpu->memory == NULL ||
        !stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0054AAC6);
    cpu->gpr[STRONGHOLD_X86_EBP] = cpu->gpr[STRONGHOLD_X86_ESP];

    /* CMP DWORD PTR [EBP+0x10],0 */
    count_va = cpu->gpr[STRONGHOLD_X86_EBP] + 0x10u;
    cpu->eip = UINT32_C(0x0054AAC8);
    if (!stronghold_guest_read32(cpu->memory, count_va, &value32)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    (void)stronghold_x86_sub32(cpu, value32, 0u);
    if (cpu->zf != 0u) {
        /* XOR EAX,EAX; POP EBP; RET */
        cpu->eip = UINT32_C(0x0054AACE);
        cpu->gpr[STRONGHOLD_X86_EAX] =
            stronghold_x86_logic32(cpu, 0u);
        cpu->eip = UINT32_C(0x0054AAD0);
        if (!stronghold_x86_pop32(
                cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EBP])) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->eip = UINT32_C(0x0054AAD1);
        if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EDX,[EBP+0xC]; MOV ECX,[EBP+8] */
    cpu->eip = UINT32_C(0x0054AAD2);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] + 0x0Cu,
            &value32)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDX] = value32;
    cpu->eip = UINT32_C(0x0054AAD5);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] + 8u,
            &value32)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_ECX] = value32;

    for (;;) {
        /* DEC DWORD PTR [EBP+0x10]; JE final */
        cpu->eip = UINT32_C(0x0054AAD8);
        if (!stronghold_guest_read32(cpu->memory, count_va, &value32)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        const uint32_t decremented = value32 - 1u;
        if (!stronghold_guest_write32(cpu->memory, count_va, decremented)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        (void)stronghold_x86_dec32(cpu, value32);
        if (cpu->zf != 0u)
            break;

        /* MOVZX EAX,WORD PTR [ECX]; TEST AX,AX; JE final */
        cpu->eip = UINT32_C(0x0054AADD);
        if (!stronghold_guest_read16(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_ECX], &value16)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)value16;
        cpu->eip = UINT32_C(0x0054AAE0);
        stronghold_x86_test16(cpu, value16);
        if (cpu->zf != 0u)
            break;

        /* CMP AX,WORD PTR [EDX]; JNE final */
        cpu->eip = UINT32_C(0x0054AAE5);
        if (!stronghold_guest_read16(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_EDX], &right16)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        stronghold_x86_cmp16(cpu, value16, right16);
        if (cpu->zf == 0u)
            break;

        /* INC ECX; INC ECX; INC EDX; INC EDX; JMP loop */
        cpu->eip = UINT32_C(0x0054AAEA);
        cpu->gpr[STRONGHOLD_X86_ECX] = stronghold_x86_inc32(
            cpu, cpu->gpr[STRONGHOLD_X86_ECX]);
        cpu->eip = UINT32_C(0x0054AAEB);
        cpu->gpr[STRONGHOLD_X86_ECX] = stronghold_x86_inc32(
            cpu, cpu->gpr[STRONGHOLD_X86_ECX]);
        cpu->eip = UINT32_C(0x0054AAEC);
        cpu->gpr[STRONGHOLD_X86_EDX] = stronghold_x86_inc32(
            cpu, cpu->gpr[STRONGHOLD_X86_EDX]);
        cpu->eip = UINT32_C(0x0054AAED);
        cpu->gpr[STRONGHOLD_X86_EDX] = stronghold_x86_inc32(
            cpu, cpu->gpr[STRONGHOLD_X86_EDX]);
        cpu->eip = UINT32_C(0x0054AAEE);
    }

    /* Final unsigned-word loads followed by 32-bit SUB EAX,ECX. */
    cpu->eip = UINT32_C(0x0054AAF0);
    if (!stronghold_guest_read16(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ECX], &left16)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)left16;
    cpu->eip = UINT32_C(0x0054AAF3);
    if (!stronghold_guest_read16(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EDX], &right16)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_ECX] = (uint32_t)right16;
    cpu->eip = UINT32_C(0x0054AAF6);
    cpu->gpr[STRONGHOLD_X86_EAX] = stronghold_x86_sub32(
        cpu, cpu->gpr[STRONGHOLD_X86_EAX],
        cpu->gpr[STRONGHOLD_X86_ECX]);

    /* POP EBP; RET (cdecl; caller owns argument cleanup). */
    cpu->eip = UINT32_C(0x0054AAF8);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0054AAF9);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}
