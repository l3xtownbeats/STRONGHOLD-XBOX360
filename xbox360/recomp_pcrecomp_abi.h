/*
 * cpu.h - runtime for the CPU-struct x86-32 recompilation model
 *         (paired with tools/lift/lift32_cpu.py).
 *
 * Lifted x86 functions operate on an explicit CPU state struct, so several
 * machine states can be live at once - which is what a hybrid build needs when
 * real library code calls back into lifted code while an outer lifted call is
 * still on the stack. See runtime/hybrid/.
 *
 * The recomp runs as a 32-bit program so register values are real 32-bit host
 * pointers: the image's data sections live at their mapped VAs and heap comes
 * from malloc - both inside the 32-bit address space - so memory operands
 * dereference directly.
 *
 * Flags are computed eagerly by helpers after arithmetic/logic ops; Jcc reads
 * the stored bits. This is verbose but mechanical and easy to verify against
 * the hardware. (A lazy-flags optimization can come later.)
 */
#ifndef STRONGHOLD_PCRECOMP_CPU_ABI_H
#define STRONGHOLD_PCRECOMP_CPU_ABI_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include "recomp_cpu.h"
#include "guest_memory.h"
#include "recomp_dispatch.h"

#define STRONGHOLD_X86_STATUS_ACCESS_VIOLATION UINT32_C(0xC0000005)
#define STRONGHOLD_X86_STATUS_UNSUPPORTED       UINT32_C(0xE0000001)

static inline void stronghold_pcrecomp_fault(CPU *c)
{
    if (c != NULL)
        c->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
}

static inline uint32_t stronghold_pcrecomp_va_add(
    CPU *c, uint32_t base, uint32_t offset)
{
    const uint64_t address = (uint64_t)base + offset;
    if (address > UINT32_MAX) {
        stronghold_pcrecomp_fault(c);
        return 0u;
    }
    return (uint32_t)address;
}

static inline uint8_t rd8(CPU *c, uint32_t address)
{
    uint8_t value = 0u;
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_read8(c->memory, address, &value))
        stronghold_pcrecomp_fault(c);
    return value;
}
static inline uint16_t rd16(CPU *c, uint32_t address)
{
    uint16_t value = 0u;
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_read16(c->memory, address, &value))
        stronghold_pcrecomp_fault(c);
    return value;
}
static inline uint32_t rd32(CPU *c, uint32_t address)
{
    uint32_t value = 0u;
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_read32(c->memory, address, &value))
        stronghold_pcrecomp_fault(c);
    return value;
}
static inline void wr8(CPU *c, uint32_t address, uint8_t value)
{
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_write8(c->memory, address, value))
        stronghold_pcrecomp_fault(c);
}
static inline void wr16(CPU *c, uint32_t address, uint16_t value)
{
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_write16(c->memory, address, value))
        stronghold_pcrecomp_fault(c);
}
static inline void wr32(CPU *c, uint32_t address, uint32_t value)
{
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_write32(c->memory, address, value))
        stronghold_pcrecomp_fault(c);
}

/* ---- partial register access (preserve unaffected bits, like x86) ---- */
#define R8L(r)        ((uint8_t)(r))
#define R8H(r)        ((uint8_t)((r) >> 8))
#define R16(r)        ((uint16_t)(r))
#define SET8L(r, v)   ((r) = ((r) & 0xFFFFFF00u) | (uint8_t)(v))
#define SET8H(r, v)   ((r) = ((r) & 0xFFFF00FFu) | ((uint32_t)(uint8_t)(v) << 8))
#define SET16(r, v)   ((r) = ((r) & 0xFFFF0000u) | (uint16_t)(v))

/* Guest memory accessors above are bounded and explicitly little-endian. */
/* ---- fs:-relative access (TIB / SEH chain) ----
 *
 * The lifter emits these for every `fs:` memory operand (SEH prologues store
 * the exception-registration record through fs:[0]). Two implementations, one
 * chosen at compile time so a single lift builds for either host:
 *
 *   MSVC default        the real segment, via the __readfsN/__writefsN
 *                       intrinsics. Correct when the host is a 1:1 Win32
 *                       process whose own TIB the guest shares.
 *   portable / non-MSVC read ordinary memory at c->fs_base + off. The host
 *                       gives each guest thread a simulated TIB and points
 *                       c->fs_base at it. This is what a non-Windows (Linux)
 *                       host needs; it also works on Windows if the host sets
 *                       c->fs_base to NtCurrentTeb() and defines
 *                       RECOMP_FS_SIMULATED.
 */
#define FS_RD8(c, off)      rd8((c), stronghold_pcrecomp_va_add((c), (c)->fs_base, (uint32_t)(off)))
#define FS_RD16(c, off)     rd16((c), stronghold_pcrecomp_va_add((c), (c)->fs_base, (uint32_t)(off)))
#define FS_RD32(c, off)     rd32((c), stronghold_pcrecomp_va_add((c), (c)->fs_base, (uint32_t)(off)))
#define FS_WR8(c, off, v)   wr8((c), stronghold_pcrecomp_va_add((c), (c)->fs_base, (uint32_t)(off)), (uint8_t)(v))
#define FS_WR16(c, off, v)  wr16((c), stronghold_pcrecomp_va_add((c), (c)->fs_base, (uint32_t)(off)), (uint16_t)(v))
#define FS_WR32(c, off, v)  wr32((c), stronghold_pcrecomp_va_add((c), (c)->fs_base, (uint32_t)(off)), (uint32_t)(v))
/* movlps/movhps and friends move a lane as bits, not as a number: a double
 * round-trip would be exact for every value except the signalling NaNs a
 * mask-producing compare leaves behind. memcpy, because the address need
 * not be aligned. */
static inline uint64_t rd64(CPU *c, uint32_t address)
{
    uint64_t value = 0u;
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_read64(c->memory, address, &value))
        stronghold_pcrecomp_fault(c);
    return value;
}
static inline void wr64(CPU *c, uint32_t address, uint64_t value)
{
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_write64(c->memory, address, value))
        stronghold_pcrecomp_fault(c);
}

/* ---- EFLAGS pack/unpack (modelled bits only) ---- */
static inline uint32_t atomic_xadd32(CPU *c, uint32_t address, uint32_t value)
{
    uint32_t old_value = 0u;
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_atomic_xadd32(c->memory, address, value, &old_value))
        stronghold_pcrecomp_fault(c);
    return old_value;
}
static inline uint32_t atomic_cmpxchg32(
    CPU *c, uint32_t address, uint32_t expected, uint32_t replacement)
{
    uint32_t old_value = 0u;
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_atomic_cmpxchg32(
            c->memory, address, expected, replacement, &old_value))
        stronghold_pcrecomp_fault(c);
    return old_value;
}
static inline uint32_t atomic_xchg32(CPU *c, uint32_t address, uint32_t value)
{
    uint32_t old_value = 0u;
    if (c == NULL || c->memory == NULL ||
        !stronghold_guest_atomic_xchg32(c->memory, address, value, &old_value))
        stronghold_pcrecomp_fault(c);
    return old_value;
}

static inline uint32_t eflags_packstatic inline uint32_t eflags_pack(CPU *c)
{
    return stronghold_x86_eflags_pack(c);
}
static inline void eflags_unpack(CPU *c, uint32_t value)
{
    stronghold_x86_eflags_unpack(c, value);
}

#ifndef STACK_BASE
#define STACK_BASE(c) 0u
#endif
static inline void push32(CPU *c, uint32_t value)
{
    if (c == NULL || c->esp < 4u) {
        stronghold_pcrecomp_fault(c);
        return;
    }
    c->esp -= 4u;
    wr32(c, STACK_BASE(c) + c->esp, value);
}
static inline uint32_t pop32(CPU *c)
{
    if (c == NULL || c->esp > UINT32_MAX - 4u) {
        stronghold_pcrecomp_fault(c);
        return 0u;
    }
    const uint32_t value = rd32(c, STACK_BASE(c) + c->esp);
    if (c->exception_code == 0u)
        c->esp += 4u;
    return value;
}

#ifndef RECOMP_TODO
#define RECOMP_TODO(va, text) do { \
    (void)(text); \
    if (c != NULL) { \
        c->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED; \
        c->eip = (uint32_t)(va); \
    } \
    return; \
} while (0)
#endif

/* The PE loader rejects rebasing until relocations are implemented. */
#define GVA(abs) ((uint32_t)(abs))

static inline bool stronghold_pcrecomp_dispatch(CPU *c, uint32_t guest_va)
{
    if (c == NULL)
        return false;
    if (c->exception_code != 0u)
        return false;
    if (c->dispatch == NULL) {
        stronghold_pcrecomp_fault(c);
        return false;
    }
    return stronghold_recomp_dispatch_call(c, guest_va);
}
#define dispatch(c, va) do { \
    if (!stronghold_pcrecomp_dispatch((c), (uint32_t)(va))) return; \
} while (0)
#define dispatch_jmp(c, va) dispatch((c), (va))

/* ---- flag helpers ---- */
static inline uint32_t parity8(uint8_t v) {
    v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return (~v) & 1;
}

/* logical ops (AND/OR/XOR/TEST): CF=OF=0 */
static inline void flags_logic32(CPU *c, uint32_t r) {
    c->cf = 0; c->of = 0; c->sf = r >> 31; c->zf = (r == 0); c->pf = parity8((uint8_t)r);
}
static inline void flags_logic8(CPU *c, uint8_t r) {
    c->cf = 0; c->of = 0; c->sf = (r >> 7) & 1; c->zf = (r == 0); c->pf = parity8(r);
}
/* cmp/sub (a - b) */
static inline uint32_t flags_sub32(CPU *c, uint32_t a, uint32_t b) {
    uint32_t r = a - b;
    c->cf = (a < b);
    c->zf = (r == 0);
    c->sf = r >> 31;
    c->of = (((a ^ b) & (a ^ r)) >> 31) & 1;
    c->af = ((a ^ b ^ r) >> 4) & 1;
    c->pf = parity8((uint8_t)r);
    return r;
}
/* add (a + b) */
static inline uint32_t flags_add32(CPU *c, uint32_t a, uint32_t b) {
    uint32_t r = a + b;
    c->cf = (r < a);
    c->zf = (r == 0);
    c->sf = r >> 31;
    c->of = ((~(a ^ b) & (a ^ r)) >> 31) & 1;
    c->af = ((a ^ b ^ r) >> 4) & 1;
    c->pf = parity8((uint8_t)r);
    return r;
}
/* inc/dec: like add/sub by 1 but CF preserved */
static inline uint32_t flags_inc32(CPU *c, uint32_t a) {
    uint32_t keepcf = c->cf, r = flags_add32(c, a, 1); c->cf = keepcf; return r;
}
static inline uint32_t flags_dec32(CPU *c, uint32_t a) {
    uint32_t keepcf = c->cf, r = flags_sub32(c, a, 1); c->cf = keepcf; return r;
}

/* ---- width-generic flag helpers (sz in {1,2,4}); used by generated code ---- */
static inline uint32_t mask_sz(int sz) { return sz == 1 ? 0xFFu : sz == 2 ? 0xFFFFu : 0xFFFFFFFFu; }
static inline uint32_t sign_sz(int sz) { return sz == 1 ? 0x80u : sz == 2 ? 0x8000u : 0x80000000u; }

static inline uint32_t flags_sub(CPU *c, uint32_t a, uint32_t b, int sz) {
    uint32_t m = mask_sz(sz), s = sign_sz(sz);
    a &= m; b &= m; uint32_t r = (a - b) & m;
    c->cf = (a < b); c->zf = (r == 0); c->sf = (r & s) != 0;
    c->of = (((a ^ b) & (a ^ r)) & s) != 0; c->af = ((a ^ b ^ r) & 0x10) != 0;
    c->pf = parity8((uint8_t)r); return r;
}
static inline uint32_t flags_add(CPU *c, uint32_t a, uint32_t b, int sz) {
    uint32_t m = mask_sz(sz), s = sign_sz(sz);
    a &= m; b &= m; uint32_t r = (a + b) & m;
    c->cf = (r < a); c->zf = (r == 0); c->sf = (r & s) != 0;
    c->of = ((~(a ^ b) & (a ^ r)) & s) != 0; c->af = ((a ^ b ^ r) & 0x10) != 0;
    c->pf = parity8((uint8_t)r); return r;
}
static inline uint32_t flags_logicz(CPU *c, uint32_t r, int sz) {
    uint32_t m = mask_sz(sz), s = sign_sz(sz); r &= m;
    c->cf = 0; c->of = 0; c->sf = (r & s) != 0; c->zf = (r == 0);
    c->pf = parity8((uint8_t)r); return r;
}
static inline uint32_t flags_incs(CPU *c, uint32_t a, int sz) {
    uint32_t keep = c->cf, r = flags_add(c, a, 1, sz); c->cf = keep; return r;
}
static inline uint32_t flags_decs(CPU *c, uint32_t a, int sz) {
    uint32_t keep = c->cf, r = flags_sub(c, a, 1, sz); c->cf = keep; return r;
}
static inline uint32_t flags_adc(CPU *c, uint32_t a, uint32_t b, int sz) {
    uint32_t m = mask_sz(sz), s = sign_sz(sz), cin = c->cf & 1;
    a &= m; b &= m; uint64_t full = (uint64_t)a + b + cin; uint32_t r = (uint32_t)full & m;
    c->cf = (full >> (sz * 8)) & 1; c->zf = (r == 0); c->sf = (r & s) != 0;
    c->of = ((~(a ^ b) & (a ^ r)) & s) != 0; c->af = ((a ^ b ^ r) & 0x10) != 0;
    c->pf = parity8((uint8_t)r); return r;
}
static inline uint32_t flags_sbb(CPU *c, uint32_t a, uint32_t b, int sz) {
    uint32_t m = mask_sz(sz), s = sign_sz(sz), bin = c->cf & 1;
    a &= m; b &= m; uint64_t full = (uint64_t)a - b - bin; uint32_t r = (uint32_t)full & m;
    c->cf = (full >> (sz * 8)) & 1; c->zf = (r == 0); c->sf = (r & s) != 0;
    c->of = (((a ^ b) & (a ^ r)) & s) != 0; c->af = ((a ^ b ^ r) & 0x10) != 0;
    c->pf = parity8((uint8_t)r); return r;
}

static inline uint32_t op_shl(CPU *c, uint32_t v, uint32_t cnt, int sz) {
    uint32_t m = mask_sz(sz); cnt &= 31; if (!cnt) return v & m;
    c->cf = (v >> (sz * 8 - cnt)) & 1; uint32_t r = (v << cnt) & m;
    c->zf = (r == 0); c->sf = (r & sign_sz(sz)) != 0; c->pf = parity8((uint8_t)r); return r;
}
static inline uint32_t op_shr(CPU *c, uint32_t v, uint32_t cnt, int sz) {
    uint32_t m = mask_sz(sz); v &= m; cnt &= 31; if (!cnt) return v;
    c->cf = (v >> (cnt - 1)) & 1; uint32_t r = v >> cnt;
    c->zf = (r == 0); c->sf = (r & sign_sz(sz)) != 0; c->pf = parity8((uint8_t)r); return r;
}
static inline uint32_t op_sar(CPU *c, uint32_t v, uint32_t cnt, int sz) {
    uint32_t m = mask_sz(sz), s = sign_sz(sz); v &= m; cnt &= 31; if (!cnt) return v;
    uint32_t ext = (v & s) ? (m << (sz * 8 - cnt)) & m : 0;
    c->cf = (v >> (cnt - 1)) & 1; uint32_t r = ((v >> cnt) | ext) & m;
    c->zf = (r == 0); c->sf = (r & s) != 0; c->pf = parity8((uint8_t)r); return r;
}

/* ---- rotates. Unlike the shifts these leave ZF/SF/PF alone, which is not an
   omission: x86 does not touch them here, and code that rotates then branches
   on the zero flag is reading the flag the PREVIOUS instruction set. ---- */
static inline uint32_t op_rol(CPU *c, uint32_t v, uint32_t cnt, int sz) {
    uint32_t m = mask_sz(sz); int w = sz * 8; v &= m;
    cnt &= 31; cnt %= (uint32_t)w; if (!cnt) return v;
    uint32_t r = ((v << cnt) | (v >> (w - cnt))) & m;
    c->cf = r & 1;
    c->of = (((r >> (w - 1)) & 1) ^ (c->cf & 1));
    return r;
}
static inline uint32_t op_ror(CPU *c, uint32_t v, uint32_t cnt, int sz) {
    uint32_t m = mask_sz(sz); int w = sz * 8; v &= m;
    cnt &= 31; cnt %= (uint32_t)w; if (!cnt) return v;
    uint32_t r = ((v >> cnt) | (v << (w - cnt))) & m;
    c->cf = (r >> (w - 1)) & 1;
    c->of = (((r >> (w - 1)) & 1) ^ ((r >> (w - 2)) & 1));
    return r;
}

/* ---- byte order ----
 *
 * bswap reverses the four bytes of a 32-bit register and touches no flags.
 * It is how a compiler writes htonl/ntohl inline, so it turns up in any code
 * that opens a socket, next to a `ror bx, 8` doing the 16-bit half.
 *
 * The 16-bit form is architecturally undefined - Intel documents it as such
 * and real parts leave the register zeroed - so a compiler never emits it and
 * this deliberately does not pretend to implement it. */
static inline uint32_t op_bswap32(uint32_t v) {
    return (v >> 24) | ((v >> 8) & 0x0000FF00u)
         | ((v << 8) & 0x00FF0000u) | (v << 24);
}

/* ---- double-precision shifts: shift `d`, feeding in bits from `s` ---- */
static inline uint32_t op_shld(CPU *c, uint32_t d, uint32_t s, uint32_t cnt, int sz) {
    uint32_t m = mask_sz(sz); int w = sz * 8;
    d &= m; s &= m; cnt &= 31;
    if (!cnt || cnt > (uint32_t)w) return d;      /* count > width is undefined */
    uint32_t r = ((d << cnt) | (s >> (w - cnt))) & m;
    c->cf = (d >> (w - cnt)) & 1;
    c->zf = (r == 0); c->sf = (r & sign_sz(sz)) != 0; c->pf = parity8((uint8_t)r);
    return r;
}
/* BSF/BSR: the index of the lowest (or highest) set bit. The flag is the
 * whole interface - ZF says whether there WAS one - and when the source is
 * zero the destination is architecturally undefined, so it is left alone
 * rather than given a value that code might come to depend on. */
static inline uint32_t op_bsf(CPU *c, uint32_t d, uint32_t s, int sz) {
    uint32_t i, n = (uint32_t)sz * 8;
    c->zf = (s == 0);
    if (s == 0) return d;
    for (i = 0; i < n; i++) if (s & (1u << i)) return i;
    return d;
}

static inline uint32_t op_bsr(CPU *c, uint32_t d, uint32_t s, int sz) {
    uint32_t i, n = (uint32_t)sz * 8;
    c->zf = (s == 0);
    if (s == 0) return d;
    for (i = n; i-- > 0; ) if (s & (1u << i)) return i;
    return d;
}

/* BT/BTS/BTR/BTC: the selected bit into CF, then the register form's own
 * change to it. The count is taken modulo the operand width - which is what
 * makes `bt eax, 33` test bit 1 and not read past the register. Only the
 * register form is expressed here; the memory form of these addresses a bit
 * string that can run past the operand, and no lifted site uses it. */
static inline uint32_t op_bittest(CPU *c, uint32_t d, uint32_t bit, int sz, int op) {
    uint32_t mask = 1u << (bit & ((uint32_t)sz * 8 - 1));
    c->cf = (d & mask) ? 1 : 0;
    switch (op) {
        case 1: return d | mask;      /* bts */
        case 2: return d & ~mask;     /* btr */
        case 3: return d ^ mask;      /* btc */
        default: return d;            /* bt  */
    }
}

/* RCL/RCR rotate through CF, so the rotated quantity is one bit wider than
 * the operand and the count is taken modulo that wider width. Writing this as
 * a bit at a time is slower than the closed form and is the version that is
 * obviously right, which for an instruction this rare is the better trade. */
static inline uint32_t op_rcl(CPU *c, uint32_t d, uint32_t cnt, int sz) {
    uint32_t n = (uint32_t)sz * 8, i;
    uint32_t mask = (n == 32) ? 0xFFFFFFFFu : ((1u << n) - 1u);
    cnt %= (n + 1);
    if (cnt == 0) return d;        /* a zero count changes no flag at all */
    for (i = 0; i < cnt; i++) {
        uint32_t top = (d >> (n - 1)) & 1u;
        d = ((d << 1) | c->cf) & mask;
        c->cf = top;
    }
    /* OF is defined only for a count of one; hardware leaves something there
     * for the rest and nothing may read it. */
    if (cnt == 1) c->of = (uint32_t)(((d >> (n - 1)) & 1u) ^ c->cf);
    return d;
}

static inline uint32_t op_rcr(CPU *c, uint32_t d, uint32_t cnt, int sz) {
    uint32_t n = (uint32_t)sz * 8, i;
    uint32_t mask = (n == 32) ? 0xFFFFFFFFu : ((1u << n) - 1u);
    cnt %= (n + 1);
    if (cnt == 0) return d;
    /* RCR sets OF from the two top bits of the RESULT, and before the rotate
     * rather than after - but only the count-of-one case is defined, and for
     * that one the two are the same thing. */
    if (cnt == 1) c->of = (uint32_t)((((d >> 1) | (c->cf << (n - 1))) >> (n - 1)) & 1u)
                        ^ (uint32_t)((((d >> 1) | (c->cf << (n - 1))) >> (n - 2)) & 1u);
    for (i = 0; i < cnt; i++) {
        uint32_t bot = d & 1u;
        d = ((d >> 1) | (c->cf << (n - 1))) & mask;
        c->cf = bot;
    }
    return d;
}

static inline uint32_t op_shrd(CPU *c, uint32_t d, uint32_t s, uint32_t cnt, int sz) {
    uint32_t m = mask_sz(sz); int w = sz * 8;
    d &= m; s &= m; cnt &= 31;
    if (!cnt || cnt > (uint32_t)w) return d;
    uint32_t r = ((d >> cnt) | (s << (w - cnt))) & m;
    c->cf = (d >> (cnt - 1)) & 1;
    c->zf = (r == 0); c->sf = (r & sign_sz(sz)) != 0; c->pf = parity8((uint8_t)r);
    return r;
}

/* ---- shifts (set flags like x86; count masked to 5 bits) ---- */
static inline uint32_t shr32(CPU *c, uint32_t v, uint32_t cnt) {
    cnt &= 31; if (!cnt) return v;
    c->cf = (v >> (cnt - 1)) & 1;
    uint32_t r = v >> cnt;
    c->zf = (r == 0); c->sf = r >> 31; c->pf = parity8((uint8_t)r);
    return r;
}
static inline uint32_t shl32(CPU *c, uint32_t v, uint32_t cnt) {
    cnt &= 31; if (!cnt) return v;
    c->cf = (v >> (32 - cnt)) & 1;
    uint32_t r = v << cnt;
    c->zf = (r == 0); c->sf = r >> 31; c->pf = parity8((uint8_t)r);
    return r;
}
static inline uint8_t shr8(CPU *c, uint8_t v, uint32_t cnt) {
    cnt &= 31; if (!cnt) return v;
    if (cnt <= 8) c->cf = (v >> (cnt - 1)) & 1;
    uint8_t r = (cnt < 8) ? (uint8_t)(v >> cnt) : 0;
    c->zf = (r == 0); c->sf = (r >> 7) & 1; c->pf = parity8(r);
    return r;
}

/* ---- x87 FPU ---- */
#include <math.h>
static inline void   fpush(CPU *c, double v) { c->fpu_top = (c->fpu_top - 1) & 7; c->st[c->fpu_top] = v; }
static inline double fpop(CPU *c) { double v = c->st[c->fpu_top]; c->fpu_top = (c->fpu_top + 1) & 7; return v; }
static inline double *fst(CPU *c, int i) { return &c->st[(c->fpu_top + i) & 7]; }

/* Guest-memory floating and integer operands. */
static inline double rdf32(CPU *c, uint32_t address)
{
    const uint32_t bits = rd32(c, address);
    float value = 0.0f;
    memcpy(&value, &bits, sizeof(value));
    return (double)value;
}
static inline double rdf64(CPU *c, uint32_t address)
{
    const uint64_t bits = rd64(c, address);
    double value = 0.0;
    memcpy(&value, &bits, sizeof(value));
    return value;
}
static inline double rdi16(CPU *c, uint32_t address) { return (double)(int16_t)rd16(c, address); }
static inline double rdi32(CPU *c, uint32_t address) { return (double)(int32_t)rd32(c, address); }
static inline double rdi64(CPU *c, uint32_t address) { return (double)(int64_t)rd64(c, address); }
static inline void wrf32(CPU *c, uint32_t address, double value)
{
    const float narrowed = (float)value;
    uint32_t bits = 0u;
    memcpy(&bits, &narrowed, sizeof(bits));
    wr32(c, address, bits);
}
static inline void wrf64(CPU *c, uint32_t address, double value)
{
    uint64_t bits = 0u;
    memcpy(&bits, &value, sizeof(bits));
    wr64(c, address, bits);
}
static inline void wri32(CPU *c, uint32_t address, double value)
{
    const int32_t narrowed = (int32_t)nearbyint(value);
    wr32(c, address, (uint32_t)narrowed);
}
static inline void wri16(CPU *c, uint32_t address, double value)
{
    const int16_t narrowed = (int16_t)nearbyint(value);
    wr16(c, address, (uint16_t)narrowed);
}
static inline void wri64(CPU *c, uint32_t address, double value)
{
    const int64_t narrowed = (int64_t)nearbyint(value);
    wr64(c, address, (uint64_t)narrowed);
}

/* fcom/fcomp: set C3/C2/C0 (st0 vs v). Cleared C1. */
static inline void fcompare(CPU *c, double a, double b) {
    uint32_t sw = c->fpu_sw & ~0x4700u;
    if      (a > b)  { /* 000 */ }
    else if (a < b)  sw |= 0x0100u;          /* C0 */
    else if (a == b) sw |= 0x4000u;          /* C3 */
    else             sw |= 0x4700u;          /* unordered: C3|C2|C0 */
    c->fpu_sw = sw;
}
/* fcomi/fucomi: the same comparison, into EFLAGS instead of the status word.
 * The P6 forms exist so a compiler can branch on a float compare without
 * going through `fnstsw ax; test ah`. Note the mapping is not the integer
 * one: "unordered" is ZF=PF=CF=1, which is why `jp` after an fcomi is the
 * NaN test, and OF/SF/AF are cleared. */
static inline void fcompare_eflags(CPU *c, double a, double b) {
    c->of = c->sf = c->af = 0;
    if      (a > b)  { c->zf = 0; c->pf = 0; c->cf = 0; }
    else if (a < b)  { c->zf = 0; c->pf = 0; c->cf = 1; }
    else if (a == b) { c->zf = 1; c->pf = 0; c->cf = 0; }
    else             { c->zf = 1; c->pf = 1; c->cf = 1; }
}
/* sahf: load AH into CF,PF,AF,ZF,SF */
static inline void do_sahf(CPU *c, uint8_t ah) {
    c->cf = ah & 1; c->pf = (ah >> 2) & 1; c->af = (ah >> 4) & 1;
    c->zf = (ah >> 6) & 1; c->sf = (ah >> 7) & 1;
}

/* ---- SSE ----
 *
 * Enough of SSE/SSE2 for a Pentium 4-era game: scalar float and double, the
 * packed moves and bitwise ops, and the compares. Packed arithmetic beyond
 * that is not here yet - it lifts to a TODO rather than silently wrong code.
 */

/* SSE memory operands preserve their exact bit patterns and allow unaligned VAs. */
static inline float rdss(CPU *c, uint32_t address)
{
    const uint32_t bits = rd32(c, address);
    float value = 0.0f;
    memcpy(&value, &bits, sizeof(value));
    return value;
}
static inline double rdsd(CPU *c, uint32_t address) { return rdf64(c, address); }
static inline XMM rdxm(CPU *c, uint32_t address)
{
    XMM value;
    for (size_t i = 0u; i < 4u; ++i)
        value.u32[i] = rd32(c, address + (uint32_t)i * 4u);
    return value;
}
static inline void wrss(CPU *c, uint32_t address, float value)
{
    uint32_t bits = 0u;
    memcpy(&bits, &value, sizeof(bits));
    wr32(c, address, bits);
}
static inline void wrsd(CPU *c, uint32_t address, double value) { wrf64(c, address, value); }
static inline void wrxm(CPU *c, uint32_t address, XMM value)
{
    for (size_t i = 0u; i < 4u; ++i)
        wr32(c, address + (uint32_t)i * 4u, value.u32[i]);
}

/* MOVSS/MOVSD loading from memory zero the rest of the register; the
 * register-to-register forms leave the high lanes alone. Getting that
 * backwards is invisible until something reads the high lanes, which is why
 * it is a named helper and not an open-coded assignment. */
static inline void sse_load_ss(XMM *d, float  v) { d->u64[0] = 0; d->u64[1] = 0; d->f32[0] = v; }
static inline void sse_load_sd(XMM *d, double v) { d->u64[0] = 0; d->u64[1] = 0; d->f64[0] = v; }

/* UCOMISS/COMISS/UCOMISD/COMISD: the comparison lands in ZF/PF/CF, and clears
 * OF/SF/AF. An unordered compare - either operand NaN - sets all three, which
 * is exactly what makes `ucomiss; jp` a NaN test and `ucomiss; jbe` mean
 * "below or equal, or unordered". Note the flags are the UNSIGNED set: the
 * compiler emits `ja`/`jbe` after a float compare, never `jg`/`jle`. */
static inline void sse_compare(CPU *c, double a, double b) {
    c->of = 0; c->sf = 0; c->af = 0;
    if (a != a || b != b) { c->zf = 1; c->pf = 1; c->cf = 1; }   /* unordered */
    else                  { c->zf = (a == b); c->pf = 0; c->cf = (a < b); }
}

/* MINSS/MAXSS are not fmin/fmax. The manual defines them as
 *     if (dst OP src) then dst else src
 * and that "else src" is load-bearing in two cases fmin gets the other way
 * round: when the operands are equal - which includes +0.0 against -0.0, so
 * min(+0,-0) is -0 but min(-0,+0) is +0 - and when either is NaN, where the
 * comparison is false and the SECOND operand wins. Written in that exact
 * shape, C's own "any compare with NaN is false" rule delivers both for free.
 * Writing it the other way round, `(src < dst) ? src : dst`, looks identical
 * and is wrong on both. */
static inline float  sse_minf(float  d, float  s) { return (d < s) ? d : s; }
static inline float  sse_maxf(float  d, float  s) { return (d > s) ? d : s; }
static inline double sse_mind(double d, double s) { return (d < s) ? d : s; }
static inline double sse_maxd(double d, double s) { return (d > s) ? d : s; }

/* CVTTSS2SI and friends yield the "integer indefinite" value when the source
 * does not fit in 32 bits, where the equivalent C cast is undefined behaviour
 * and may trap. One comparison buys a defined answer that matches hardware. */
static inline int32_t sse_cvtt_i32(double v) {
    return (v >= -2147483648.0 && v < 2147483648.0) ? (int32_t)v : (int32_t)0x80000000;
}

/* ---- BT / BTS / BTR / BTC ----
 *
 * With a memory destination and a register bit index, the index is NOT masked
 * to the operand size: it selects a dword away from the base address, which is
 * how a bitmap of arbitrary size gets addressed. Masking it the way the
 * register form does would quietly read and write the wrong word - the kind of
 * wrong that shows up as unrelated corruption much later.
 *
 * op: 0 test, 1 set, 2 reset, 3 complement. CF receives the bit as it was. */
static inline uint32_t bit_string_op(CPU *c, uint32_t addr, int32_t idx, int op)
{
    uint32_t a = addr + 4u * (uint32_t)(idx >> 5);
    unsigned b = (unsigned)(idx & 31);
    uint32_t w = rd32(c, a);
    c->cf = (w >> b) & 1u;
    if      (op == 1) w |=  (1u << b);
    else if (op == 2) w &= ~(1u << b);
    else if (op == 3) w ^=  (1u << b);
    if (op) wr32(c, a, w);
    return c->cf;
}

/* The register form, where the index really is taken modulo the width. */
static inline uint32_t bit_reg_op(CPU *c, uint32_t *r, uint32_t idx, int op)
{
    unsigned b = idx & 31u;
    c->cf = (*r >> b) & 1u;
    if      (op == 1) *r |=  (1u << b);
    else if (op == 2) *r &= ~(1u << b);
    else if (op == 3) *r ^=  (1u << b);
    return c->cf;
}

/* ---- 80-bit extended precision ----
 *
 * The x87 stack here is modelled as doubles, which is right for almost
 * everything - but `fld tbyte` and `fstp tbyte` name the hardware's own
 * 80-bit format directly, and a compiler emits them to spill a register
 * without losing precision. Reading one as anything else returns nonsense.
 *
 * The format is a sign bit, a 15-bit exponent biased by 16383, and a 64-bit
 * mantissa whose integer bit is EXPLICIT - unlike float and double, where it
 * is implied. Converting to double loses the extra bits, which is the same
 * loss the rest of this model already accepts.
 */
static inline double rdf80(CPU *c, uint32_t address)
{
    unsigned char bytes[10];
    for (size_t i = 0u; i < sizeof(bytes); ++i)
        bytes[i] = rd8(c, address + (uint32_t)i);
    uint64_t mantissa = 0u;
    uint16_t sign_exponent = 0u;
    memcpy(&mantissa, bytes, 8u);
    memcpy(&sign_exponent, bytes + 8u, 2u);
    const int sign = (sign_exponent >> 15) & 1;
    const int exponent = sign_exponent & 0x7FFF;
    if (exponent == 0 && mantissa == 0u) return sign ? -0.0 : 0.0;
    if (exponent == 0x7FFF) {
        if ((mantissa << 1) != 0u) return (double)NAN;
        return sign ? -(double)INFINITY : (double)INFINITY;
    }
    const double m = (double)mantissa * 5.4210108624275222e-20;
    return ldexp(sign ? -m : m, exponent - 16383 + 1);
}
static inline void wrf80(CPU *c, uint32_t address, double value)
{
    unsigned char bytes[10] = { 0 };
    uint64_t mantissa = 0u;
    uint16_t sign_exponent = 0u;
    if (value != value) {
        sign_exponent = 0x7FFFu; mantissa = UINT64_C(0xC000000000000000);
    } else if (value == (double)INFINITY || value == -(double)INFINITY) {
        sign_exponent = 0x7FFFu; mantissa = UINT64_C(0x8000000000000000);
        if (value < 0.0) sign_exponent |= 0x8000u;
    } else if (value != 0.0) {
        int exponent = 0;
        const double m = frexp(signbit(value) ? -value : value, &exponent);
        mantissa = (uint64_t)ldexp(m, 64);
        sign_exponent = (uint16_t)((exponent - 1 + 16383) & 0x7FFF);
        if (signbit(value)) sign_exponent |= 0x8000u;
    } else if (signbit(value)) {
        sign_exponent = 0x8000u;
    }
    memcpy(bytes, &mantissa, 8u);
    memcpy(bytes + 8u, &sign_exponent, 2u);
    for (size_t i = 0u; i < sizeof(bytes); ++i)
        wr8(c, address + (uint32_t)i, bytes[i]);
}

/* FPREM: the remainder of st0/st1 with the quotient truncated toward zero,
 * which is what fmod computes. The hardware may reduce only partially and set
 * C2 to say "call me again"; computing the whole thing at once means C2 is
 * always clear, and the loop the compiler wrote around it runs once. */
static inline double fprem_op(CPU *c, double a, double b)
{
    c->fpu_sw &= ~0x0400u;              /* C2 = 0: reduction complete */
    return fmod(a, b);
}
/* The packed integer ops that saturate rather than wrap. PADDSW and friends
 * clamp to the lane's own range instead of carrying into the next lane, and
 * the arithmetic has to be done a width up for the clamp to see the overflow
 * at all - which is the whole reason these are functions and not expressions
 * in the generated code. */
static inline int8_t   sse_sat_i8 (int32_t v) { return v >  127 ?  127 : v < -128 ? -128 : (int8_t)v; }
static inline int16_t  sse_sat_i16(int32_t v) { return v >  32767 ?  32767 : v < -32768 ? -32768 : (int16_t)v; }
static inline uint8_t  sse_sat_u8 (int32_t v) { return v >  255 ?  255 : v < 0 ? 0 : (uint8_t)v; }
static inline uint16_t sse_sat_u16(int32_t v) { return v > 65535 ? 65535 : v < 0 ? 0 : (uint16_t)v; }

#endif /* STRONGHOLD_PCRECOMP_CPU_ABI_H */
