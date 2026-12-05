#include "../pcrecomp_abi/recomp_pcrecomp_abi_guestmem.h"

/* Manual, address-locked translation of Stronghold.exe sub_53D6FC.
 * Exact byte range and SHA-256 are recorded in functions.json.
 *
 * The original routine uses PUSH/POP to materialize two constants. Preserve
 * those guest-stack accesses rather than replacing them with host immediates.
 */
static bool stronghold_hd_push_pop_immediate(
    CPU *c, uint32_t immediate, uint32_t *value)
{
    uint32_t old_esp;
    uint32_t new_esp;

    if (c == NULL || c->memory == NULL || value == NULL)
        return false;
    old_esp = c->esp;
    if (old_esp < 4u) {
        stronghold_pcrecomp_fault(c);
        return false;
    }
    new_esp = old_esp - 4u;
    if (!stronghold_guest_write32(c->memory, new_esp, immediate) ||
        !stronghold_guest_read32(c->memory, new_esp, value)) {
        stronghold_pcrecomp_fault(c);
        return false;
    }
    c->esp = old_esp;
    return true;
}

static bool stronghold_hd_return(CPU *c)
{
    uint32_t return_va;

    if (c == NULL)
        return false;
    return_va = pop32(c);
    if (c->exception_code != 0u)
        return false;
    c->eip = return_va;
    return true;
}

void stronghold_hd_sub_53D6FC(CPU *c)
{
    uint32_t input;
    uint32_t index;
    uint32_t key;
    uint32_t result;

    if (c == NULL)
        return;

    /* MOV EAX,[ESP+4] */
    input = rd32(c, stronghold_pcrecomp_va_add(c, c->esp, 4u));
    if (c->exception_code != 0u)
        return;
    c->eax = input;

    /* XOR ECX,ECX */
    c->ecx = stronghold_x86_logic32(c, 0u);

    /* CMP EAX,[ECX*8+0x0063EB50]; JE match; INC ECX; CMP ECX,45; JB loop */
    for (index = 0u; index < 0x2Du; ++index) {
        key = rd32(c, UINT32_C(0x0063EB50) + c->ecx * 8u);
        if (c->exception_code != 0u)
            return;
        (void)stronghold_x86_sub32(c, c->eax, key);
        if (c->zf != 0u) {
            /* MOV EAX,[ECX*8+0x0063EB54] */
            result = rd32(c, UINT32_C(0x0063EB54) + c->ecx * 8u);
            if (c->exception_code != 0u)
                return;
            c->eax = result;
            (void)stronghold_hd_return(c);
            return;
        }

        c->ecx = stronghold_x86_inc32(c, c->ecx);
        (void)stronghold_x86_sub32(c, c->ecx, 0x2Du);
        if (c->cf == 0u)
            break;
    }

    /* LEA ECX,[EAX-0x13]; CMP ECX,0x11; JA fallback */
    c->ecx = c->eax - 0x13u;
    (void)stronghold_x86_sub32(c, c->ecx, 0x11u);
    if (c->cf == 0u && c->zf == 0u) {
        /* ADD EAX,0xFFFFFF44; PUSH 0x0E; POP ECX; CMP ECX,EAX */
        c->eax = stronghold_x86_add32(c, c->eax, UINT32_C(0xFFFFFF44));
        if (!stronghold_hd_push_pop_immediate(c, 0x0Eu, &result))
            return;
        c->ecx = result;
        (void)stronghold_x86_sub32(c, c->ecx, c->eax);

        /* SBB EAX,EAX: the result is 0 or -1 according to incoming CF. */
        c->eax = stronghold_x86_sub32(c, 0u, c->cf);
        c->eax = stronghold_x86_logic32(c, c->eax & c->ecx);
        c->eax = stronghold_x86_add32(c, c->eax, 8u);
    } else {
        /* PUSH 0x0D; POP EAX */
        if (!stronghold_hd_push_pop_immediate(c, 0x0Du, &result))
            return;
        c->eax = result;
    }

    (void)stronghold_hd_return(c);
}
