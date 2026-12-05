#include "../pcrecomp_abi/recomp_pcrecomp_abi_guestmem.h"

/* Manual, address-locked translation of Stronghold.exe sub_53D6FC.
 * The byte range and SHA-256 are recorded in functions.json. */
void stronghold_hd_sub_53D6FC(CPU *c)
{
    uint32_t input;
    uint32_t index;

    if (c == NULL)
        return;

    input = rd32(c, c->esp + 4u);
    if (c->exception_code != 0u)
        return;

    for (index = 0u; index < 0x2Du; ++index) {
        const uint32_t key = rd32(c, 0x0063EB50u + index * 8u);
        if (c->exception_code != 0u)
            return;
        if (input == key) {
            c->ecx = index;
            c->eax = rd32(c, 0x0063EB54u + index * 8u);
            if (c->exception_code != 0u)
                return;
            c->eip = pop32(c);
            return;
        }
    }

    c->ecx = input - 0x13u;
    if (c->ecx <= 0x11u) {
        c->eax = 0x0Du;
    } else {
        c->eax = input - 0xBCu;
        c->ecx = 0x0Eu;
        c->eax = (0x0Eu < c->eax) ? 0x16u : 0x08u;
    }

    if (c->exception_code != 0u)
        return;
    c->eip = pop32(c);
}
