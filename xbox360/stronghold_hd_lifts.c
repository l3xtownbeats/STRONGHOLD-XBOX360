#include "stronghold_hd_lifts.h"

#include "recomp_call.h"
#include "recomp_dispatch.h"

static void stronghold_x86_cmp8(
    StrongholdX86CpuState *cpu, uint8_t left, uint8_t right);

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
/* Stronghold HD VA 0x00401000: bounded 400x400 byte-table predicate.
 * Exact 54-byte body SHA-256:
 * 76bc1088fc5acf1488ef8c0e89a0272e29e9a37d151a850fb74d57b0cf3ed7ad
 * The exact HD executable contains 28 direct CALL sites.
 */
void stronghold_hd_lift_00401000(StrongholdX86CpuState *cpu)
{
    uint32_t esp = 0u;
    uint32_t x = 0u;
    uint32_t y = 0u;
    uint8_t cell = 0u;
    uint32_t flags = 0u;

    if (cpu == NULL)
        return;
    if (cpu->memory == NULL) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EDX,[ESP+4] */
    cpu->eip = UINT32_C(0x00401000);
    esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if ((uint64_t)esp + 4u > UINT32_MAX ||
        !stronghold_guest_read32(cpu->memory, esp + 4u, &x)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDX] = x;

    /* CMP EDX,399; JA false */
    cpu->eip = UINT32_C(0x00401004);
    (void)stronghold_x86_sub32(cpu, x, UINT32_C(0x18F));
    if (stronghold_x86_condition(cpu, STRONGHOLD_X86_CC_A))
        goto false_result;

    /* MOV EAX,[ESP+8] */
    cpu->eip = UINT32_C(0x0040100C);
    if ((uint64_t)esp + 8u > UINT32_MAX ||
        !stronghold_guest_read32(cpu->memory, esp + 8u, &y)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = y;

    /* CMP EAX,399; JA false */
    cpu->eip = UINT32_C(0x00401010);
    (void)stronghold_x86_sub32(cpu, y, UINT32_C(0x18F));
    if (stronghold_x86_condition(cpu, STRONGHOLD_X86_CC_A))
        goto false_result;

    /* IMUL EAX,EAX,400. The unsigned range checks guarantee that the
     * positive product fits; IMUL defines only CF/OF for this instruction. */
    cpu->eip = UINT32_C(0x00401017);
    flags = stronghold_x86_eflags_pack(cpu) &
        ~(STRONGHOLD_X86_CF | STRONGHOLD_X86_OF);
    stronghold_x86_eflags_unpack(cpu, flags);
    cpu->gpr[STRONGHOLD_X86_EAX] = y * UINT32_C(400);

    /* ADD EAX,EDX */
    cpu->eip = UINT32_C(0x0040101D);
    cpu->gpr[STRONGHOLD_X86_EAX] = stronghold_x86_add32(
        cpu, cpu->gpr[STRONGHOLD_X86_EAX], x);

    /* CMP BYTE PTR [EAX+ECX+0xBC],0 */
    cpu->eip = UINT32_C(0x0040101F);
    const uint32_t cell_va = cpu->gpr[STRONGHOLD_X86_EAX] +
        cpu->gpr[STRONGHOLD_X86_ECX] + UINT32_C(0xBC);
    if (!stronghold_guest_read8(cpu->memory, cell_va, &cell)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    stronghold_x86_cmp8(cpu, cell, 0u);
    if (cpu->zf != 0u) {
        cpu->eip = UINT32_C(0x00401031); /* XOR EAX,EAX */
        cpu->gpr[STRONGHOLD_X86_EAX] =
            stronghold_x86_logic32(cpu, 0u);
        cpu->eip = UINT32_C(0x00401033); /* RET 8 */
        if (!stronghold_x86_ret32(cpu, cpu->memory, 8u))
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EAX,1 does not change flags. */
    cpu->eip = UINT32_C(0x00401029);
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
    cpu->eip = UINT32_C(0x0040102E); /* RET 8 */
    if (!stronghold_x86_ret32(cpu, cpu->memory, 8u))
        cpu->exception_code = UINT32_C(0xC0000005);
    return;

false_result:
    /* XOR EAX,EAX; RET 8 */
    cpu->eip = UINT32_C(0x00401031);
    cpu->gpr[STRONGHOLD_X86_EAX] =
        stronghold_x86_logic32(cpu, 0u);
    cpu->eip = UINT32_C(0x00401033);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 8u))
        cpu->exception_code = UINT32_C(0xC0000005);
}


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


/* Stronghold HD VA 0x00467F70 — periodic WinMM audio callback.
 *
 * Verified bytes from the exact pinned HD executable:
 *   467F70..467F8B  gate on global audio state
 *   467F8B..467F9C  compare callback busy state; set re-entry guard
 *   467F9C..467FB3  query Miles AIL_sample_status through the live PE IAT
 *   467FB3..467FC2  status != 4: call 0x0041E890
 *   467FCF..467FD4  status == 4: call 0x00467360
 *   467FC2/467FD4  clear 0x008586DC
 *   467FCC/467FDE  RET 0x14
 *
 * The IAT target at 0x005522FC and both internal callees are dispatched from
 * the runtime table. No host function pointer is made from a guest VA.
 */
enum {
    STRONGHOLD_HD_AUDIO_FLAG_A = 0x008586D8u,
    STRONGHOLD_HD_AUDIO_REENTRY = 0x008586DCu,
    STRONGHOLD_HD_AUDIO_ENABLED = 0x009DDE28u,
    STRONGHOLD_HD_AUDIO_SKIP = 0x009DDF7Cu,
    STRONGHOLD_HD_AUDIO_SAMPLE_ACTIVE = 0x009DDE40u,
    STRONGHOLD_HD_AUDIO_SAMPLE_HANDLE = 0x009DDF90u,
    STRONGHOLD_HD_AUDIO_OBJECT = 0x009DDE20u,
    STRONGHOLD_HD_AIL_SAMPLE_STATUS_IAT = 0x005522FCu,
    STRONGHOLD_X86_STATUS_UNSUPPORTED = 0xE0000001u
};

static bool stronghold_hd_audio_read32(
    StrongholdX86CpuState *cpu, uint32_t instruction_va,
    uint32_t guest_va, uint32_t *value)
{
    cpu->eip = instruction_va;
    if (cpu->memory == NULL ||
        !stronghold_guest_read32(cpu->memory, guest_va, value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return false;
    }
    return true;
}

static bool stronghold_hd_audio_write32(
    StrongholdX86CpuState *cpu, uint32_t instruction_va,
    uint32_t guest_va, uint32_t value)
{
    cpu->eip = instruction_va;
    if (cpu->memory == NULL ||
        !stronghold_guest_write32(cpu->memory, guest_va, value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return false;
    }
    return true;
}

static bool stronghold_hd_audio_call(
    StrongholdX86CpuState *cpu,
    uint32_t call_instruction_va,
    uint32_t return_va,
    uint32_t target_va)
{
    if (cpu == NULL || cpu->memory == NULL || cpu->dispatch == NULL ||
        target_va == 0u) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        return false;
    }
    cpu->eip = return_va;
    if (!stronghold_x86_call32(cpu, cpu->memory, target_va)) {
        cpu->eip = call_instruction_va;
        cpu->exception_code = UINT32_C(0xC0000005);
        return false;
    }

    const StrongholdRecompDispatch *const dispatch = cpu->dispatch;
    if (dispatch->count > dispatch->capacity ||
        (dispatch->capacity != 0u && dispatch->entries == NULL)) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        return false;
    }

    bool found = false;
    for (size_t i = 0u; i < dispatch->count; ++i) {
        if (dispatch->entries[i].guest_va != target_va)
            continue;
        if (cpu->dispatch_depth >= 1024u) {
            cpu->exception_code = UINT32_C(0xC00000FD);
            return false;
        }
        ++cpu->dispatch_depth;
        dispatch->entries[i].function(cpu);
        --cpu->dispatch_depth;
        found = true;
        break;
    }
    if (!found || cpu->exception_code != 0u || cpu->eip != return_va) {
        if (cpu->exception_code == 0u)
            cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        return false;
    }
    return true;
}


static bool stronghold_hd_audio_call_one_argument(
    StrongholdX86CpuState *cpu,
    uint32_t call_instruction_va,
    uint32_t return_va,
    uint32_t target_va,
    uint32_t argument,
    bool callee_cleans_argument)
{
    if (cpu == NULL || cpu->memory == NULL || cpu->dispatch == NULL ||
        target_va == 0u)
        return false;

    const uint32_t original_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    cpu->eip = call_instruction_va;
    if (!stronghold_x86_push32(cpu, cpu->memory, argument)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return false;
    }
    cpu->eip = return_va;
    if (!stronghold_x86_call32(cpu, cpu->memory, target_va)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return false;
    }

    const StrongholdRecompDispatch *const dispatch = cpu->dispatch;
    if (dispatch->count > dispatch->capacity ||
        (dispatch->capacity != 0u && dispatch->entries == NULL)) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        return false;
    }

    bool found = false;
    for (size_t i = 0u; i < dispatch->count; ++i) {
        if (dispatch->entries[i].guest_va != target_va)
            continue;
        if (cpu->dispatch_depth >= 1024u) {
            cpu->exception_code = UINT32_C(0xC00000FD);
            return false;
        }
        ++cpu->dispatch_depth;
        dispatch->entries[i].function(cpu);
        --cpu->dispatch_depth;
        found = true;
        break;
    }
    if (!found || cpu->exception_code != 0u || cpu->eip != return_va) {
        if (cpu->exception_code == 0u)
            cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        return false;
    }

    if (!callee_cleans_argument) {
        const uint32_t after_call = cpu->gpr[STRONGHOLD_X86_ESP];
        if (after_call > UINT32_MAX - 4u) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return false;
        }
        cpu->gpr[STRONGHOLD_X86_ESP] = after_call + 4u;
    }
    if (cpu->gpr[STRONGHOLD_X86_ESP] != original_esp) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        return false;
    }
    return true;
}

/* Stronghold HD VA 0x004664A0, parameter-zero stop/cleanup branch.
 *
 * The nonzero parameter selects a different channel-stop path and remains
 * gated. This function covers the zero-parameter path used by 0x0041E890:
 * clear the per-object flag, set the global stop guard, stop/release a
 * non-empty sample only when its index is present, release the queued buffer
 * index when present, reset both indices to -1, set object state +0x188 to 1,
 * clear global 0x8586D8 and [this+0x2464], then RET 4.
 *
 * The live AIL_stop_sample IAT slot is read from the guest image. The
 * refcount/release helper at 0x535878 is a separately dispatched guest entry;
 * no file/audio manager is emulated in this leaf.
 */
void stronghold_hd_lift_004664A0(StrongholdX86CpuState *cpu)
{
    uint32_t argument = 0u;
    uint32_t object_enabled = 0u;
    uint32_t current_sample_index = UINT32_MAX;
    uint32_t queued_buffer_index = UINT32_MAX;
    uint32_t sample_handle = 0u;
    uint32_t end_sample_stub = 0u;

    if (cpu == NULL)
        return;
    if (cpu->memory == NULL ||
        cpu->gpr[STRONGHOLD_X86_ESP] > UINT32_MAX - 4u ||
        !stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ESP] + 4u, &argument)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    if (argument != 0u) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        return;
    }

    const uint32_t object = cpu->gpr[STRONGHOLD_X86_ECX];
    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x004664A6), object + 8u, &object_enabled))
        return;
    (void)stronghold_x86_sub32(cpu, object_enabled, 0u);
    if (cpu->zf != 0u) {
        cpu->eip = UINT32_C(0x0046655B);
        if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
            cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    if (!stronghold_hd_audio_write32(
            cpu, UINT32_C(0x004664B8), object + 0x20u, 0u) ||
        !stronghold_hd_audio_write32(
            cpu, UINT32_C(0x004664BE), UINT32_C(0x008586D8), 1u))
        return;

    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x004664C8), object + 0x174u,
            &current_sample_index))
        goto stop_cleanup_fault;
    if (current_sample_index != UINT32_MAX) {
        if (!stronghold_hd_audio_read32(
                cpu, UINT32_C(0x004664D0), object + 0x170u,
                &sample_handle) ||
            !stronghold_hd_audio_read32(
                cpu, UINT32_C(0x004664D7), UINT32_C(0x00552300),
                &end_sample_stub))
            goto stop_cleanup_fault;

        /* AIL_end_sample is stdcall and consumes its one DWORD argument. */
        if (!stronghold_hd_audio_call_one_argument(
                cpu, UINT32_C(0x004664D7), UINT32_C(0x004664DD),
                end_sample_stub, sample_handle, true))
            goto stop_cleanup_fault;

        /* The resource refcount helper is cdecl; the caller removes its arg. */
        if (!stronghold_hd_audio_call_one_argument(
                cpu, UINT32_C(0x004664E4), UINT32_C(0x004664E9),
                UINT32_C(0x00535878), current_sample_index, false))
            goto stop_cleanup_fault;
    }

    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x004664EC), object + 0x178u,
            &queued_buffer_index))
        goto stop_cleanup_fault;
    cpu->gpr[STRONGHOLD_X86_EAX] = queued_buffer_index;
    if (queued_buffer_index != UINT32_MAX) {
        if (!stronghold_hd_audio_call_one_argument(
                cpu, UINT32_C(0x004664F6), UINT32_C(0x004664FC),
                UINT32_C(0x00535878), queued_buffer_index, false))
            goto stop_cleanup_fault;
    }

    if (!stronghold_hd_audio_write32(
            cpu, UINT32_C(0x004664FF), object + 0x178u, UINT32_MAX) ||
        !stronghold_hd_audio_write32(
            cpu, UINT32_C(0x00466505), object + 0x174u, UINT32_MAX) ||
        !stronghold_hd_audio_write32(
            cpu, UINT32_C(0x0046650B), object + 0x188u, 1u) ||
        !stronghold_hd_audio_write32(
            cpu, UINT32_C(0x00466515), UINT32_C(0x008586D8), 0u) ||
        !stronghold_hd_audio_write32(
            cpu, UINT32_C(0x0046651C), object + 0x2464u, 0u))
        return;

    cpu->eip = UINT32_C(0x00466524);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
        cpu->exception_code = UINT32_C(0xC0000005);
    return;

stop_cleanup_fault:
    /* The stop guard is owned by this routine; do not strand it on error. */
    (void)stronghold_guest_write32(
        cpu->memory, UINT32_C(0x008586D8), 0u);
}

/* Stronghold HD VA 0x0041E890: call the parameter-zero audio stop branch,
 * then clear [this+0x154] and [this+0x2464]. */
void stronghold_hd_lift_0041E890(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return;
    if (cpu->memory == NULL || cpu->dispatch == NULL) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        return;
    }

    const uint32_t object = cpu->gpr[STRONGHOLD_X86_ECX];
    if (!stronghold_hd_audio_call_one_argument(
            cpu, UINT32_C(0x0041E895), UINT32_C(0x0041E89A),
            UINT32_C(0x004664A0), 0u, true))
        return;

    if (!stronghold_hd_audio_write32(
            cpu, UINT32_C(0x0041E89A), object + 0x154u, 0u) ||
        !stronghold_hd_audio_write32(
            cpu, UINT32_C(0x0041E8A4), object + 0x2464u, 0u))
        return;

    cpu->eip = UINT32_C(0x0041E8AF);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

static void stronghold_hd_audio_callback_return(
    StrongholdX86CpuState *cpu, uint32_t ret_va)
{
    cpu->eip = ret_va;
    if (cpu->memory == NULL ||
        !stronghold_x86_ret32(cpu, cpu->memory, 0x14u))
        cpu->exception_code = UINT32_C(0xC0000005);
}


/* Stronghold HD VA 0x00467360 — bounded first stage of the sample refill
 * routine. This slice covers the two object-state guards and the real
 * AIL_sample_buffer_ready import. If Miles reports no ready buffer (-1), the
 * original function returns immediately. A valid buffer enters the larger
 * refill/copy/AIL_load_sample_buffer path, which remains gated until its
 * helper functions have individual lifts and differential tests. */
void stronghold_hd_lift_00467360(StrongholdX86CpuState *cpu)
{
    uint32_t object_enabled = 0u;
    uint32_t object_buffer = 0u;
    uint32_t sample_handle = 0u;
    uint32_t buffer_ready_stub = 0u;

    if (cpu == NULL)
        return;

    const uint32_t object = cpu->gpr[STRONGHOLD_X86_ECX];
    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x00467363), object + 8u, &object_enabled))
        return;
    (void)stronghold_x86_sub32(cpu, object_enabled, 0u);
    if (cpu->zf != 0u)
        goto no_buffer_return;

    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x0046736D), object + 4u, &object_buffer))
        return;
    (void)stronghold_x86_sub32(cpu, object_buffer, 0u);
    if (cpu->zf != 0u)
        goto no_buffer_return;

    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x00467377), object + 0x170u, &sample_handle) ||
        !stronghold_hd_audio_read32(
            cpu, UINT32_C(0x0046737F), UINT32_C(0x005522B8),
            &buffer_ready_stub))
        return;

    if (!stronghold_hd_audio_call_one_argument(
            cpu, UINT32_C(0x0046737F), UINT32_C(0x00467385),
            buffer_ready_stub, sample_handle, true))
        return;

    /* CMP EBX,-1; JE 0x4674AC. No other state changes before this branch. */
    if (cpu->gpr[STRONGHOLD_X86_EAX] == UINT32_MAX)
        goto no_buffer_return;

    /* A buffer is available. The next original instructions call the
     * per-sample copy helper at 0x535F06 and the chunk manager at 0x468A60.
     * Do not fabricate these transfers until those guest functions have lifts. */
    cpu->eip = UINT32_C(0x00467390);
    cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
    return;

no_buffer_return:
    cpu->eip = UINT32_C(0x004674AC);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

void stronghold_hd_lift_00467F70(StrongholdX86CpuState *cpu)
{
    uint32_t value = 0u;
    uint32_t sample_handle = 0u;
    uint32_t sample_status_stub = 0u;

    if (cpu == NULL)
        return;

    /* CMP [0x8586D8],0; JNE 0x467FDE */
    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x00467F70),
            STRONGHOLD_HD_AUDIO_FLAG_A, &value))
        return;
    (void)stronghold_x86_sub32(cpu, value, 0u);
    if (cpu->zf == 0u) {
        stronghold_hd_audio_callback_return(cpu, UINT32_C(0x00467FDE));
        return;
    }

    /* CMP [0x8586DC],0; JNE 0x467FDE */
    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x00467F79),
            STRONGHOLD_HD_AUDIO_REENTRY, &value))
        return;
    (void)stronghold_x86_sub32(cpu, value, 0u);
    if (cpu->zf == 0u) {
        stronghold_hd_audio_callback_return(cpu, UINT32_C(0x00467FDE));
        return;
    }

    /* CMP [0x9DDE28],0; JE 0x467FDE */
    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x00467F82),
            STRONGHOLD_HD_AUDIO_ENABLED, &value))
        return;
    (void)stronghold_x86_sub32(cpu, value, 0u);
    if (cpu->zf != 0u) {
        stronghold_hd_audio_callback_return(cpu, UINT32_C(0x00467FDE));
        return;
    }

    /* CMP [0x9DDF7C],0; MOV [0x8586DC],1 */
    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x00467F8B),
            STRONGHOLD_HD_AUDIO_SKIP, &value))
        return;
    (void)stronghold_x86_sub32(cpu, value, 0u);
    if (!stronghold_hd_audio_write32(
            cpu, UINT32_C(0x00467F92),
            STRONGHOLD_HD_AUDIO_REENTRY, 1u))
        return;

    /* JNE 0x467FD4: guard is set then cleared on this path. */
    if (cpu->zf == 0u)
        goto callback_stream_cleanup;

    /* CMP [0x9DDE40],0; JE 0x467FD4 */
    if (!stronghold_hd_audio_read32(
            cpu, UINT32_C(0x00467F9E),
            STRONGHOLD_HD_AUDIO_SAMPLE_ACTIVE, &value))
        goto callback_fault;
    (void)stronghold_x86_sub32(cpu, value, 0u);
    if (cpu->zf == 0u) {
        /* MOV EAX,[0x9DDF90]; PUSH EAX; CALL DWORD PTR [0x5522FC].
         * The IAT is read at runtime so the PE loader's resolved stub is honored. */
        if (!stronghold_hd_audio_read32(
                cpu, UINT32_C(0x00467FA7),
                STRONGHOLD_HD_AUDIO_SAMPLE_HANDLE, &sample_handle) ||
            !stronghold_hd_audio_read32(
                cpu, UINT32_C(0x00467FAD),
                STRONGHOLD_HD_AIL_SAMPLE_STATUS_IAT, &sample_status_stub))
            goto callback_fault;

        cpu->gpr[STRONGHOLD_X86_EAX] = sample_handle;
        cpu->eip = UINT32_C(0x00467FAE); /* PUSH EAX */
        if (!stronghold_x86_push32(cpu, cpu->memory, sample_handle)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            goto callback_fault;
        }
        if (!stronghold_hd_audio_call(
                cpu, UINT32_C(0x00467FAD),
                UINT32_C(0x00467FB3), sample_status_stub))
            goto callback_fault;

        /* CMP EAX,4; MOV ECX,0x9DDE20 */
        (void)stronghold_x86_sub32(
            cpu, cpu->gpr[STRONGHOLD_X86_EAX], 4u);
        cpu->gpr[STRONGHOLD_X86_ECX] = STRONGHOLD_HD_AUDIO_OBJECT;

        if (cpu->zf != 0u) {
            /* JE 0x467FCF; CALL 0x467360 */
            if (!stronghold_hd_audio_call(
                    cpu, UINT32_C(0x00467FCF),
                    UINT32_C(0x00467FD4), UINT32_C(0x00467360)))
                goto callback_fault;
            goto callback_stream_cleanup;
        }

        /* CALL 0x41E890 */
        if (!stronghold_hd_audio_call(
                cpu, UINT32_C(0x00467FBD),
                UINT32_C(0x00467FC2), UINT32_C(0x0041E890)))
            goto callback_fault;
        goto callback_idle_cleanup;
    }

    /* Sample inactive: branch directly to the streaming cleanup address. */
    goto callback_stream_cleanup;

callback_idle_cleanup:
    if (!stronghold_hd_audio_write32(
            cpu, UINT32_C(0x00467FC2),
            STRONGHOLD_HD_AUDIO_REENTRY, 0u))
        return;
    stronghold_hd_audio_callback_return(cpu, UINT32_C(0x00467FCC));
    return;

callback_stream_cleanup:
    if (!stronghold_hd_audio_write32(
            cpu, UINT32_C(0x00467FD4),
            STRONGHOLD_HD_AUDIO_REENTRY, 0u))
        return;
    stronghold_hd_audio_callback_return(cpu, UINT32_C(0x00467FDE));
    return;

callback_fault:
    /* Do not leave the original callback's re-entry guard stuck when an
     * unresolved Mss32/internal guest target fails closed. Preserve the fault
     * code and restore only the guard word owned by this callback. */
    (void)stronghold_guest_write32(
        cpu->memory, STRONGHOLD_HD_AUDIO_REENTRY, 0u);
}

 
/* REPNE SCASB updates ECX/EDI after each successful comparison and leaves
 * EIP at the REP instruction if a guest read faults. */
static bool stronghold_x86_repne_scas8(
    StrongholdX86CpuState *cpu, uint32_t instruction_va)
{
    while (cpu->gpr[STRONGHOLD_X86_ECX] != 0u) {
        uint8_t memory_byte = 0u;
        cpu->eip = instruction_va;
        if (!stronghold_guest_read8(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_EDI], &memory_byte))
            return false;

        stronghold_x86_cmp8(
            cpu, (uint8_t)cpu->gpr[STRONGHOLD_X86_EAX], memory_byte);
        cpu->gpr[STRONGHOLD_X86_ECX] -= 1u;
        if ((stronghold_x86_eflags_pack(cpu) & STRONGHOLD_X86_DF) != 0u)
            cpu->gpr[STRONGHOLD_X86_EDI] -= 1u;
        else
            cpu->gpr[STRONGHOLD_X86_EDI] += 1u;
        if (cpu->zf != 0u)
            break;
    }
    return true;
}

/* Stronghold HD VA 0x00548970: reverse byte search (strrchr semantics).
 * The first REPNE SCASB finds the NUL; STD and the second scan search back
 * from the terminator. CLD is executed on both found and not-found returns.
 */
void stronghold_hd_lift_00548970(StrongholdX86CpuState *cpu)
{
    uint32_t value32 = 0u;
    uint8_t target = 0u;
    uint8_t probe = 0u;

    if (cpu == NULL)
        return;

    /* PUSH EBP; MOV EBP,ESP; PUSH EDI */
    cpu->eip = UINT32_C(0x00548970);
    if (cpu->memory == NULL ||
        !stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x00548971);
    cpu->gpr[STRONGHOLD_X86_EBP] = cpu->gpr[STRONGHOLD_X86_ESP];
    cpu->eip = UINT32_C(0x00548973);
    if (!stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EDI,[EBP+8]; XOR EAX,EAX; OR ECX,-1 */
    cpu->eip = UINT32_C(0x00548974);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] + 8u, &value32)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDI] = value32;
    cpu->eip = UINT32_C(0x00548977);
    cpu->gpr[STRONGHOLD_X86_EAX] =
        stronghold_x86_logic32(cpu, 0u);
    cpu->eip = UINT32_C(0x00548979);
    cpu->gpr[STRONGHOLD_X86_ECX] =
        stronghold_x86_logic32(cpu, UINT32_MAX);

    /* REPNE SCASB: find the terminating NUL. */
    if (!stronghold_x86_repne_scas8(cpu, UINT32_C(0x0054897C))) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* ADD ECX,1; NEG ECX; SUB EDI,1 */
    cpu->eip = UINT32_C(0x0054897E);
    cpu->gpr[STRONGHOLD_X86_ECX] = stronghold_x86_add32(
        cpu, cpu->gpr[STRONGHOLD_X86_ECX], 1u);
    cpu->eip = UINT32_C(0x00548981);
    cpu->gpr[STRONGHOLD_X86_ECX] = stronghold_x86_sub32(
        cpu, 0u, cpu->gpr[STRONGHOLD_X86_ECX]);
    cpu->eip = UINT32_C(0x00548983);
    cpu->gpr[STRONGHOLD_X86_EDI] = stronghold_x86_sub32(
        cpu, cpu->gpr[STRONGHOLD_X86_EDI], 1u);

    /* MOV AL,[EBP+0xC]; STD; REPNE SCASB backwards. */
    cpu->eip = UINT32_C(0x00548986);
    if (!stronghold_guest_read8(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] + 0x0Cu, &target)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] =
        (cpu->gpr[STRONGHOLD_X86_EAX] & UINT32_C(0xFFFFFF00)) |
        (uint32_t)target;
    cpu->eip = UINT32_C(0x00548989);
    stronghold_x86_eflags_unpack(
        cpu, stronghold_x86_eflags_pack(cpu) | STRONGHOLD_X86_DF);
    if (!stronghold_x86_repne_scas8(cpu, UINT32_C(0x0054898A))) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* ADD EDI,1; CMP BYTE PTR [EDI],AL */
    cpu->eip = UINT32_C(0x0054898C);
    cpu->gpr[STRONGHOLD_X86_EDI] = stronghold_x86_add32(
        cpu, cpu->gpr[STRONGHOLD_X86_EDI], 1u);
    cpu->eip = UINT32_C(0x0054898F);
    if (!stronghold_guest_read8(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EDI], &probe)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    stronghold_x86_cmp8(cpu, target, probe);
    if (cpu->zf != 0u) {
        /* MOV EAX,EDI */
        cpu->eip = UINT32_C(0x00548997);
        cpu->gpr[STRONGHOLD_X86_EAX] =
            cpu->gpr[STRONGHOLD_X86_EDI];
    } else {
        /* XOR EAX,EAX */
        cpu->eip = UINT32_C(0x00548993);
        cpu->gpr[STRONGHOLD_X86_EAX] =
            stronghold_x86_logic32(cpu, 0u);
    }

    /* CLD; POP EDI; LEAVE; RET */
    cpu->eip = UINT32_C(0x00548999);
    stronghold_x86_eflags_unpack(
        cpu, stronghold_x86_eflags_pack(cpu) & ~STRONGHOLD_X86_DF);
    cpu->eip = UINT32_C(0x0054899A);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0054899B);
    cpu->gpr[STRONGHOLD_X86_ESP] = cpu->gpr[STRONGHOLD_X86_EBP];
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0054899C);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

 
/* Stronghold HD VA 0x0045AB10: byte fill through a thiscall descriptor
 * at ECX+4 (destination), ECX+8 (signed byte count), ECX+0xC (fill value).
 */
void stronghold_hd_lift_0045AB10(StrongholdX86CpuState *cpu)
{
    uint32_t value = 0u;
    uint32_t destination = 0u;
    uint32_t count = 0u;
    uint32_t fill = 0u;

    if (cpu == NULL)
        return;

    /* PUSH EBP; MOV EBP,ESP; SUB ESP,0xC */
    cpu->eip = UINT32_C(0x0045AB10);
    if (cpu->memory == NULL ||
        !stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB11);
    cpu->gpr[STRONGHOLD_X86_EBP] = cpu->gpr[STRONGHOLD_X86_ESP];
    cpu->eip = UINT32_C(0x0045AB13);
    cpu->gpr[STRONGHOLD_X86_ESP] -= 0x0Cu;

    /* MOV EAX,[ECX+4]; MOV EDX,[ECX+8]; MOV [EBP-0xC],EAX */
    cpu->eip = UINT32_C(0x0045AB16);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ECX] + 4u,
            &destination)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = destination;
    cpu->eip = UINT32_C(0x0045AB19);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ECX] + 8u, &count)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDX] = count;
    cpu->eip = UINT32_C(0x0045AB1C);
    if (!stronghold_guest_write32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] - 0x0Cu,
            cpu->gpr[STRONGHOLD_X86_EAX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV EAX,[ECX+0xC]; PUSH EBX; PUSH EDI */
    cpu->eip = UINT32_C(0x0045AB1F);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_ECX] + 0x0Cu, &fill)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = fill;
    cpu->eip = UINT32_C(0x0045AB22);
    if (!stronghold_x86_push32(
            cpu, cpu->memory, cpu->gpr[STRONGHOLD_X86_EBX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB23);
    if (!stronghold_x86_push32(
            cpu, cpu->memory, cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* MOV [EBP-8],EDX; MOV [EBP-4],EAX; reload EDI/EBX/EAX locals. */
    cpu->eip = UINT32_C(0x0045AB24);
    if (!stronghold_guest_write32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] - 8u,
            cpu->gpr[STRONGHOLD_X86_EDX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB27);
    if (!stronghold_guest_write32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] - 4u,
            cpu->gpr[STRONGHOLD_X86_EAX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB2A);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] - 0x0Cu,
            &destination)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDI] = destination;
    cpu->eip = UINT32_C(0x0045AB2D);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] - 8u, &count)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EBX] = count;
    cpu->eip = UINT32_C(0x0045AB30);
    if (!stronghold_guest_read32(
            cpu->memory, cpu->gpr[STRONGHOLD_X86_EBP] - 4u, &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = value;

    for (;;) {
        /* CMP EBX,0; JLE done */
        cpu->eip = UINT32_C(0x0045AB33);
        (void)stronghold_x86_sub32(
            cpu, cpu->gpr[STRONGHOLD_X86_EBX], 0u);
        if (stronghold_x86_condition(cpu, STRONGHOLD_X86_CC_LE))
            break;

        /* MOV [EDI],AL; SUB EBX,1; ADD EDI,1; JMP loop */
        cpu->eip = UINT32_C(0x0045AB38);
        if (!stronghold_guest_write8(
                cpu->memory, cpu->gpr[STRONGHOLD_X86_EDI],
                (uint8_t)cpu->gpr[STRONGHOLD_X86_EAX])) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->eip = UINT32_C(0x0045AB3A);
        cpu->gpr[STRONGHOLD_X86_EBX] = stronghold_x86_sub32(
            cpu, cpu->gpr[STRONGHOLD_X86_EBX], 1u);
        cpu->eip = UINT32_C(0x0045AB3D);
        cpu->gpr[STRONGHOLD_X86_EDI] = stronghold_x86_add32(
            cpu, cpu->gpr[STRONGHOLD_X86_EDI], 1u);
        cpu->eip = UINT32_C(0x0045AB40);
    }

    /* POP EDI; POP EBX; MOV ESP,EBP; POP EBP; RET */
    cpu->eip = UINT32_C(0x0045AB42);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB43);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EBX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB44);
    cpu->gpr[STRONGHOLD_X86_ESP] = cpu->gpr[STRONGHOLD_X86_EBP];
    cpu->eip = UINT32_C(0x0045AB46);
    if (!stronghold_x86_pop32(
            cpu, cpu->memory, &cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB47);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

 
/* Stronghold HD VA 0x0045AB50: descriptor word fill. The loop decrements
 * the signed byte count by two and writes a full word while count > 0;
 * odd positive counts therefore write one final word past the nominal byte
 * count, exactly as the original instruction stream does.
 */
void stronghold_hd_lift_0045AB50(StrongholdX86CpuState *cpu)
{
    uint32_t destination = 0u, count = 0u, fill = 0u, value = 0u;
    if (cpu == NULL)
        return;

    cpu->eip = UINT32_C(0x0045AB50);
    if (cpu->memory == NULL ||
        !stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB51);
    cpu->gpr[STRONGHOLD_X86_EBP] = cpu->gpr[STRONGHOLD_X86_ESP];
    cpu->eip = UINT32_C(0x0045AB53);
    cpu->gpr[STRONGHOLD_X86_ESP] -= 0x0Cu;

    cpu->eip = UINT32_C(0x0045AB56);
    if (!stronghold_guest_read32(cpu->memory,
            cpu->gpr[STRONGHOLD_X86_ECX] + 4u, &destination)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = destination;
    cpu->eip = UINT32_C(0x0045AB59);
    if (!stronghold_guest_read32(cpu->memory,
            cpu->gpr[STRONGHOLD_X86_ECX] + 8u, &count)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDX] = count;
    cpu->eip = UINT32_C(0x0045AB5C);
    if (!stronghold_guest_write32(cpu->memory,
            cpu->gpr[STRONGHOLD_X86_EBP] - 0x0Cu,
            cpu->gpr[STRONGHOLD_X86_EAX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    cpu->eip = UINT32_C(0x0045AB5F);
    if (!stronghold_guest_read32(cpu->memory,
            cpu->gpr[STRONGHOLD_X86_ECX] + 0x0Cu, &fill)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = fill;
    cpu->eip = UINT32_C(0x0045AB62);
    if (!stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EBX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB63);
    if (!stronghold_x86_push32(cpu, cpu->memory,
                               cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB64);
    if (!stronghold_guest_write32(cpu->memory,
            cpu->gpr[STRONGHOLD_X86_EBP] - 8u,
            cpu->gpr[STRONGHOLD_X86_EDX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB67);
    if (!stronghold_guest_write32(cpu->memory,
            cpu->gpr[STRONGHOLD_X86_EBP] - 4u,
            cpu->gpr[STRONGHOLD_X86_EAX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB6A);
    if (!stronghold_guest_read32(cpu->memory,
            cpu->gpr[STRONGHOLD_X86_EBP] - 0x0Cu, &destination)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDI] = destination;
    cpu->eip = UINT32_C(0x0045AB6D);
    if (!stronghold_guest_read32(cpu->memory,
            cpu->gpr[STRONGHOLD_X86_EBP] - 8u, &count)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EBX] = count;
    cpu->eip = UINT32_C(0x0045AB70);
    if (!stronghold_guest_read32(cpu->memory,
            cpu->gpr[STRONGHOLD_X86_EBP] - 4u, &value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = value;

    for (;;) {
        cpu->eip = UINT32_C(0x0045AB73);
        (void)stronghold_x86_sub32(
            cpu, cpu->gpr[STRONGHOLD_X86_EBX], 0u);
        if (stronghold_x86_condition(cpu, STRONGHOLD_X86_CC_LE))
            break;

        cpu->eip = UINT32_C(0x0045AB78);
        if (!stronghold_guest_write16(cpu->memory,
                cpu->gpr[STRONGHOLD_X86_EDI],
                (uint16_t)cpu->gpr[STRONGHOLD_X86_EAX])) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        cpu->eip = UINT32_C(0x0045AB7B);
        cpu->gpr[STRONGHOLD_X86_EBX] = stronghold_x86_sub32(
            cpu, cpu->gpr[STRONGHOLD_X86_EBX], 2u);
        cpu->eip = UINT32_C(0x0045AB7E);
        cpu->gpr[STRONGHOLD_X86_EDI] = stronghold_x86_add32(
            cpu, cpu->gpr[STRONGHOLD_X86_EDI], 2u);
        cpu->eip = UINT32_C(0x0045AB81);
    }

    cpu->eip = UINT32_C(0x0045AB83);
    if (!stronghold_x86_pop32(cpu,cpu->memory,
            &cpu->gpr[STRONGHOLD_X86_EDI])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB84);
    if (!stronghold_x86_pop32(cpu,cpu->memory,
            &cpu->gpr[STRONGHOLD_X86_EBX])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB85);
    cpu->gpr[STRONGHOLD_X86_ESP] = cpu->gpr[STRONGHOLD_X86_EBP];
    cpu->eip = UINT32_C(0x0045AB87);
    if (!stronghold_x86_pop32(cpu,cpu->memory,
            &cpu->gpr[STRONGHOLD_X86_EBP])) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0045AB88);
    if (!stronghold_x86_ret32(cpu,cpu->memory,0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

/* Stronghold HD VA 0x0046B2B0:
 * MOV EDX,[ESP+4]; XOR EAX,EAX;
 * CMP DWORD PTR [ECX+EDX*4+0x6A4],0FFFFFFFFh;
 * SETNE AL; RET 4.
 * Exact binary: Stronghold.exe SHA-256
 * 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0.
 * Direct CALL inventory: 66 call sites.
 */
void stronghold_hd_lift_0046B2B0(StrongholdX86CpuState *cpu)
{
    uint32_t esp;
    uint32_t index;
    uint32_t slot_va;
    uint32_t slot_value;

    if (cpu == NULL)
        return;
    if (cpu->exception_code != 0u)
        return;
    if (cpu->memory == NULL) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* 0046B2B0: MOV EDX,[ESP+4] */
    cpu->eip = UINT32_C(0x0046B2B0);
    esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (esp > UINT32_MAX - 4u ||
        !stronghold_guest_read32(cpu->memory, esp + 4u, &index)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDX] = index;

    /* 0046B2B4: XOR EAX,EAX */
    cpu->eip = UINT32_C(0x0046B2B4);
    cpu->gpr[STRONGHOLD_X86_EAX] = stronghold_x86_logic32(cpu, 0u);

    /* 0046B2B6: CMP [ECX+EDX*4+0x6A4],FFFFFFFFh.
     * x86 effective-address arithmetic wraps modulo 2^32. */
    cpu->eip = UINT32_C(0x0046B2B6);
    slot_va = cpu->gpr[STRONGHOLD_X86_ECX] + index * 4u +
              UINT32_C(0x6A4);
    if (!stronghold_guest_read32(cpu->memory, slot_va, &slot_value)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    (void)stronghold_x86_sub32(cpu, slot_value, UINT32_MAX);

    /* 0046B2BE: SETNE AL. SETcc leaves EFLAGS unchanged. */
    cpu->eip = UINT32_C(0x0046B2BE);
    cpu->gpr[STRONGHOLD_X86_EAX] = cpu->zf == 0u ? 1u : 0u;

    /* 0046B2C1: RET 4 */
    cpu->eip = UINT32_C(0x0046B2C1);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

/* Stronghold HD VA 0x0046B2D0: count non-sentinel entries in eight
 * consecutive object slots. The locked Stronghold.exe has four direct CALL
 * sites to this leaf. All slot reads use bounded guest-memory access.
 *
 * OR EDX,-1; XOR EAX,EAX; then eight CMP/conditional increments; RET.
 * The first active slot uses LEA EAX,[EDX+2] (EDX is -1), producing one.
 */
void stronghold_hd_lift_0046B2D0(StrongholdX86CpuState *cpu)
{
    static const uint32_t compare_eips[8] = {
        UINT32_C(0x0046B2D5), UINT32_C(0x0046B2E0),
        UINT32_C(0x0046B2EB), UINT32_C(0x0046B2F6),
        UINT32_C(0x0046B301), UINT32_C(0x0046B30C),
        UINT32_C(0x0046B317), UINT32_C(0x0046B322)
    };
    static const uint32_t field_offsets[8] = {
        UINT32_C(0x6A8), UINT32_C(0x6AC), UINT32_C(0x6B0),
        UINT32_C(0x6B4), UINT32_C(0x6B8), UINT32_C(0x6BC),
        UINT32_C(0x6C0), UINT32_C(0x6C4)
    };

    if (cpu == NULL || cpu->exception_code != 0u)
        return;
    if (cpu->memory == NULL) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* 0046B2D0: OR EDX,-1. 0046B2D3: XOR EAX,EAX. */
    cpu->eip = UINT32_C(0x0046B2D0);
    cpu->gpr[STRONGHOLD_X86_EDX] = UINT32_MAX;
    cpu->gpr[STRONGHOLD_X86_EDX] =
        stronghold_x86_logic32(cpu, cpu->gpr[STRONGHOLD_X86_EDX]);
    cpu->eip = UINT32_C(0x0046B2D3);
    cpu->gpr[STRONGHOLD_X86_EAX] = stronghold_x86_logic32(cpu, 0u);

    for (uint32_t i = 0u; i < 8u; ++i) {
        const uint64_t address =
            (uint64_t)cpu->gpr[STRONGHOLD_X86_ECX] + field_offsets[i];
        uint32_t value = 0u;

        cpu->eip = compare_eips[i];
        if (address > UINT32_MAX ||
            !stronghold_guest_read32(
                cpu->memory, (uint32_t)address, &value)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        (void)stronghold_x86_sub32(
            cpu, value, cpu->gpr[STRONGHOLD_X86_EDX]);
        if (cpu->zf != 0u)
            continue;

        if (i == 0u) {
            /* 0046B2DD: LEA EAX,[EDX+2], flags unchanged. */
            cpu->eip = UINT32_C(0x0046B2DD);
            cpu->gpr[STRONGHOLD_X86_EAX] =
                cpu->gpr[STRONGHOLD_X86_EDX] + 2u;
        } else {
            /* Later slots use ADD EAX,1; its flags survive through RET. */
            static const uint32_t add_eips[7] = {
                UINT32_C(0x0046B2E8), UINT32_C(0x0046B2F3),
                UINT32_C(0x0046B2FE), UINT32_C(0x0046B309),
                UINT32_C(0x0046B314), UINT32_C(0x0046B31F),
                UINT32_C(0x0046B32A)
            };
            cpu->eip = add_eips[i - 1u];
            cpu->gpr[STRONGHOLD_X86_EAX] = stronghold_x86_add32(
                cpu, cpu->gpr[STRONGHOLD_X86_EAX], 1u);
        }
    }

    /* 0046B32D: RET. */
    cpu->eip = UINT32_C(0x0046B32D);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 0u))
        cpu->exception_code = UINT32_C(0xC0000005);
}

/* Stronghold HD VA 0x0046B450.
 * Reads a category key from [index*4+0x00A0B764], then counts active
 * handle slots whose matching global category key equals that argument.
 * The pinned executable contains eight direct CALL sites to this leaf.
 *
 * The original preserves ESI, returns through RET 4, and uses the same
 * sentinel handle value as 0x0046B2B0 / 0x0046B2D0.
 */
void stronghold_hd_lift_0046B450(StrongholdX86CpuState *cpu)
{
    static const uint32_t entry_offsets[8] = {
        UINT32_C(0x6A8), UINT32_C(0x6AC), UINT32_C(0x6B0),
        UINT32_C(0x6B4), UINT32_C(0x6B8), UINT32_C(0x6BC),
        UINT32_C(0x6C0), UINT32_C(0x6C4)
    };
    static const uint32_t category_addresses[8] = {
        UINT32_C(0x00A0B768), UINT32_C(0x00A0B76C),
        UINT32_C(0x00A0B770), UINT32_C(0x00A0B774),
        UINT32_C(0x00A0B778), UINT32_C(0x00A0B77C),
        UINT32_C(0x00A0B780), UINT32_C(0x00A0B784)
    };
    static const uint32_t entry_cmp_eips[8] = {
        UINT32_C(0x0046B461), UINT32_C(0x0046B474),
        UINT32_C(0x0046B487), UINT32_C(0x0046B49A),
        UINT32_C(0x0046B4AD), UINT32_C(0x0046B4C0),
        UINT32_C(0x0046B4D3), UINT32_C(0x0046B4E6)
    };
    static const uint32_t category_cmp_eips[8] = {
        UINT32_C(0x0046B469), UINT32_C(0x0046B47C),
        UINT32_C(0x0046B48F), UINT32_C(0x0046B4A2),
        UINT32_C(0x0046B4B5), UINT32_C(0x0046B4C8),
        UINT32_C(0x0046B4DB), UINT32_C(0x0046B4EF)
    };
    static const uint32_t count_update_eips[8] = {
        UINT32_C(0x0046B471), UINT32_C(0x0046B484),
        UINT32_C(0x0046B497), UINT32_C(0x0046B4AA),
        UINT32_C(0x0046B4BD), UINT32_C(0x0046B4D0),
        UINT32_C(0x0046B4E3), UINT32_C(0x0046B4F7)
    };

    uint32_t esp;
    uint32_t index;
    uint32_t category_key;
    uint32_t original_esi;

    if (cpu == NULL || cpu->exception_code != 0u)
        return;
    if (cpu->memory == NULL) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }

    /* 0046B450: MOV EDX,[ESP+4]. */
    cpu->eip = UINT32_C(0x0046B450);
    esp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (esp > UINT32_MAX - 4u ||
        !stronghold_guest_read32(cpu->memory, esp + 4u, &index)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDX] = index;

    /* 0046B454: MOV EDX,[EDX*4+0x00A0B764]. */
    cpu->eip = UINT32_C(0x0046B454);
    const uint32_t category_table_slot =
        UINT32_C(0x00A0B764) + index * 4u;
    if (!stronghold_guest_read32(
            cpu->memory, category_table_slot, &category_key)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->gpr[STRONGHOLD_X86_EDX] = category_key;

    /* 0046B45B: PUSH ESI. 0046B45C: OR ESI,-1. 0046B45F: XOR EAX,EAX. */
    cpu->eip = UINT32_C(0x0046B45B);
    original_esi = cpu->gpr[STRONGHOLD_X86_ESI];
    if (!stronghold_x86_push32(cpu, cpu->memory, original_esi)) {
        cpu->exception_code = UINT32_C(0xC0000005);
        return;
    }
    cpu->eip = UINT32_C(0x0046B45C);
    cpu->gpr[STRONGHOLD_X86_ESI] =
        stronghold_x86_logic32(cpu, UINT32_MAX);
    cpu->eip = UINT32_C(0x0046B45F);
    cpu->gpr[STRONGHOLD_X86_EAX] = stronghold_x86_logic32(cpu, 0u);

    for (uint32_t i = 0u; i < 8u; ++i) {
        uint32_t handle_value = 0u;

        /* The eighth CMP is followed by POP ESI before its category compare. */
        cpu->eip = entry_cmp_eips[i];
        const uint32_t entry_address =
            cpu->gpr[STRONGHOLD_X86_ECX] + entry_offsets[i];
        if (!stronghold_guest_read32(
                cpu->memory, entry_address, &handle_value)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        (void)stronghold_x86_sub32(
            cpu, handle_value, cpu->gpr[STRONGHOLD_X86_ESI]);

        if (i == 7u) {
            /* 0046B4EC: POP ESI; does not change arithmetic flags. */
            cpu->eip = UINT32_C(0x0046B4EC);
            if (!stronghold_x86_pop32(
                    cpu, cpu->memory,
                    &cpu->gpr[STRONGHOLD_X86_ESI])) {
                cpu->exception_code = UINT32_C(0xC0000005);
                return;
            }
        }

        if (cpu->zf != 0u)
            continue;

        /* CMP the parallel global category against the caller's key. */
        cpu->eip = category_cmp_eips[i];
        uint32_t slot_category = 0u;
        if (!stronghold_guest_read32(
                cpu->memory, category_addresses[i], &slot_category)) {
            cpu->exception_code = UINT32_C(0xC0000005);
            return;
        }
        (void)stronghold_x86_sub32(
            cpu, slot_category, cpu->gpr[STRONGHOLD_X86_EDX]);
        if (cpu->zf == 0u)
            continue;

        if (i == 0u) {
            /* 0046B471: LEA EAX,[ESI+2], flags unchanged. */
            cpu->eip = count_update_eips[i];
            cpu->gpr[STRONGHOLD_X86_EAX] =
                cpu->gpr[STRONGHOLD_X86_ESI] + 2u;
        } else {
            /* All subsequent matching slots use ADD EAX,1. */
            cpu->eip = count_update_eips[i];
            cpu->gpr[STRONGHOLD_X86_EAX] = stronghold_x86_add32(
                cpu, cpu->gpr[STRONGHOLD_X86_EAX], 1u);
        }
    }

    /* 0046B4FA: RET 4. ESI is already restored by POP at 0046B4EC. */
    cpu->eip = UINT32_C(0x0046B4FA);
    if (!stronghold_x86_ret32(cpu, cpu->memory, 4u))
        cpu->exception_code = UINT32_C(0xC0000005);
}
