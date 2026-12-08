#include "recomp_cpu.h"

#include "guest_memory.h"

#include <string.h>

#define STRONGHOLD_X86_ARITH_FLAGS ( \
    STRONGHOLD_X86_CF | STRONGHOLD_X86_PF | STRONGHOLD_X86_AF | \
    STRONGHOLD_X86_ZF | STRONGHOLD_X86_SF | STRONGHOLD_X86_OF)

static bool even_parity8(uint8_t value)
{
    value ^= (uint8_t)(value >> 4);
    value &= 0x0Fu;
    return ((0x6996u >> value) & 1u) == 0u;
}

uint32_t stronghold_x86_eflags_pack(const StrongholdX86CpuState *cpu)
{
    uint32_t flags;
    if (cpu == NULL)
        return STRONGHOLD_X86_FIXED;
    flags = cpu->eflags & ~STRONGHOLD_X86_ARITH_FLAGS;
    if (cpu->cf) flags |= STRONGHOLD_X86_CF;
    if (cpu->pf) flags |= STRONGHOLD_X86_PF;
    if (cpu->af) flags |= STRONGHOLD_X86_AF;
    if (cpu->zf) flags |= STRONGHOLD_X86_ZF;
    if (cpu->sf) flags |= STRONGHOLD_X86_SF;
    if (cpu->of) flags |= STRONGHOLD_X86_OF;
    return flags | STRONGHOLD_X86_FIXED;
}

void stronghold_x86_eflags_unpack(StrongholdX86CpuState *cpu, uint32_t value)
{
    if (cpu == NULL)
        return;
    cpu->eflags = value | STRONGHOLD_X86_FIXED;
    cpu->cf = (value & STRONGHOLD_X86_CF) != 0u;
    cpu->pf = (value & STRONGHOLD_X86_PF) != 0u;
    cpu->af = (value & STRONGHOLD_X86_AF) != 0u;
    cpu->zf = (value & STRONGHOLD_X86_ZF) != 0u;
    cpu->sf = (value & STRONGHOLD_X86_SF) != 0u;
    cpu->of = (value & STRONGHOLD_X86_OF) != 0u;
}

void stronghold_x86_cpu_reset(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return;
    memset(cpu, 0, sizeof(*cpu));
    cpu->eflags = STRONGHOLD_X86_FIXED;
    cpu->x87_cw = UINT16_C(0x037F);
    cpu->x87_top = 0u;
    cpu->fpu_top = 0;
}

bool stronghold_x86_cpu_bind_runtime(
    StrongholdX86CpuState *cpu,
    struct StrongholdGuestMemory *memory,
    const struct StrongholdRecompDispatch *dispatch)
{
    if (cpu == NULL || memory == NULL || dispatch == NULL)
        return false;
    cpu->memory = memory;
    cpu->dispatch = dispatch;
    cpu->dispatch_depth = 0u;
    cpu->exception_code = 0u;
    return true;
}

bool stronghold_x86_insb(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return false;
    if (cpu->exception_code != 0u)
        return false;
    /*
     * Port-I/O remains explicitly fail-closed until a verified guest device
     * map is available. No fabricated input byte or implicit EDI mutation.
     */
    cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED_IO;
    return false;
}

static bool stronghold_x86_fs_address(
    StrongholdX86CpuState *cpu,
    uint32_t offset,
    size_t width,
    uint32_t *guest_address)
{
    if (cpu == NULL)
        return false;
    if (cpu->exception_code != 0u)
        return false;
    if (guest_address == NULL || cpu->memory == NULL || cpu->fs_base == 0u) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }

    const uint64_t address = (uint64_t)cpu->fs_base + (uint64_t)offset;
    if (address > UINT32_MAX ||
        !stronghold_guest_memory_contains(
            cpu->memory, (uint32_t)address, width)) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    *guest_address = (uint32_t)address;
    return true;
}

bool stronghold_x86_fs_read8(
    StrongholdX86CpuState *cpu, uint32_t offset, uint8_t *value)
{
    uint32_t address = 0u;
    if (value == NULL ||
        !stronghold_x86_fs_address(cpu, offset, sizeof(*value), &address)) {
        if (cpu != NULL && cpu->exception_code == 0u)
            cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    if (!stronghold_guest_read8(cpu->memory, address, value)) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    return true;
}

bool stronghold_x86_fs_read16(
    StrongholdX86CpuState *cpu, uint32_t offset, uint16_t *value)
{
    uint32_t address = 0u;
    if (value == NULL ||
        !stronghold_x86_fs_address(cpu, offset, sizeof(*value), &address)) {
        if (cpu != NULL && cpu->exception_code == 0u)
            cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    if (!stronghold_guest_read16(cpu->memory, address, value)) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    return true;
}

bool stronghold_x86_fs_read32(
    StrongholdX86CpuState *cpu, uint32_t offset, uint32_t *value)
{
    uint32_t address = 0u;
    if (value == NULL ||
        !stronghold_x86_fs_address(cpu, offset, sizeof(*value), &address)) {
        if (cpu != NULL && cpu->exception_code == 0u)
            cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    if (!stronghold_guest_read32(cpu->memory, address, value)) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    if (offset == 0u)
        stronghold_x86_note_fs_exception_list_read(cpu, *value);
    return true;
}

bool stronghold_x86_fs_write8(
    StrongholdX86CpuState *cpu, uint32_t offset, uint8_t value)
{
    uint32_t address = 0u;
    if (!stronghold_x86_fs_address(cpu, offset, sizeof(value), &address))
        return false;
    if (!stronghold_guest_write8(cpu->memory, address, value)) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    return true;
}

bool stronghold_x86_fs_write16(
    StrongholdX86CpuState *cpu, uint32_t offset, uint16_t value)
{
    uint32_t address = 0u;
    if (!stronghold_x86_fs_address(cpu, offset, sizeof(value), &address))
        return false;
    if (!stronghold_guest_write16(cpu->memory, address, value)) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    return true;
}

void stronghold_x86_note_fs_exception_list_write(
    StrongholdX86CpuState *cpu, uint32_t value)
{
    if (cpu == NULL)
        return;

    cpu->fs_exception_list_previous_write_eip =
        cpu->fs_exception_list_last_write_eip;
    cpu->fs_exception_list_previous_write_value =
        cpu->fs_exception_list_last_write_value;
    cpu->fs_exception_list_previous_write_esp =
        cpu->fs_exception_list_last_write_esp;
    cpu->fs_exception_list_previous_write_ebp =
        cpu->fs_exception_list_last_write_ebp;
    cpu->fs_exception_list_last_write_eip = cpu->eip;
    cpu->fs_exception_list_last_write_value = value;
    cpu->fs_exception_list_last_write_esp = cpu->esp;
    cpu->fs_exception_list_last_write_ebp =
        cpu->gpr[STRONGHOLD_X86_EBP];

    if (cpu->fs_exception_list_trace_count <
        STRONGHOLD_X86_FS_WRITE_TRACE_CAPACITY) {
        StrongholdX86FsExceptionWriteTrace *const trace =
            &cpu->fs_exception_list_trace[
                cpu->fs_exception_list_trace_count++];
        trace->eip = cpu->eip;
        trace->value = value;
        trace->esp = cpu->esp;
        trace->ebp = cpu->gpr[STRONGHOLD_X86_EBP];
    }
    ++cpu->fs_exception_list_write_count;
}

void stronghold_x86_note_fs_exception_list_read(
    StrongholdX86CpuState *cpu, uint32_t value)
{
    if (cpu == NULL ||
        cpu->fs_exception_list_read_trace_count >=
            STRONGHOLD_X86_FS_READ_TRACE_CAPACITY)
        return;
    StrongholdX86FsExceptionReadTrace *const trace =
        &cpu->fs_exception_list_read_trace[
            cpu->fs_exception_list_read_trace_count++];
    trace->eip = cpu->eip;
    trace->value = value;
    trace->esp = cpu->esp;
    trace->ebp = cpu->gpr[STRONGHOLD_X86_EBP];
}

void stronghold_x86_note_seh_registration_store(
    StrongholdX86CpuState *cpu, uint32_t address, uint32_t value)
{
    if (cpu == NULL || cpu->memory == NULL || cpu->fs_base == 0u ||
        cpu->fs_base > UINT32_MAX - 8u ||
        cpu->seh_registration_store_trace_count >=
            STRONGHOLD_X86_SEH_STORE_TRACE_CAPACITY)
        return;

    bool relevant = cpu->eip >= UINT32_C(0x0053F384) &&
        cpu->eip < UINT32_C(0x0053F3E0);
    for (uint32_t i = 0u; !relevant &&
         i < cpu->fs_exception_list_trace_count &&
         i < STRONGHOLD_X86_FS_WRITE_TRACE_CAPACITY; ++i) {
        relevant = cpu->fs_exception_list_trace[i].value == address;
    }
    if (!relevant)
        return;

    uint32_t stack_base = 0u;
    uint32_t stack_limit = 0u;
    if (!stronghold_guest_read32(
            cpu->memory, cpu->fs_base + 4u, &stack_base) ||
        !stronghold_guest_read32(
            cpu->memory, cpu->fs_base + 8u, &stack_limit) ||
        stack_limit == 0u || stack_base <= stack_limit ||
        address < stack_limit || (uint64_t)address + 4u > stack_base)
        return;

    StrongholdX86SehRegistrationStoreTrace *const trace =
        &cpu->seh_registration_store_trace[
            cpu->seh_registration_store_trace_count++];
    trace->eip = cpu->eip;
    trace->address = address;
    trace->value = value;
    trace->esp = cpu->esp;
    trace->ebp = cpu->gpr[STRONGHOLD_X86_EBP];
}

bool stronghold_x86_fs_write32(
    StrongholdX86CpuState *cpu, uint32_t offset, uint32_t value)
{
    uint32_t address = 0u;
    if (!stronghold_x86_fs_address(cpu, offset, sizeof(value), &address))
        return false;
    if (!stronghold_guest_write32(cpu->memory, address, value)) {
        cpu->exception_code = STRONGHOLD_X86_STATUS_ACCESS_VIOLATION;
        return false;
    }
    if (offset == 0u)
        stronghold_x86_note_fs_exception_list_write(cpu, value);
    return true;
}

static uint32_t arithmetic_szp(uint32_t result)
{
    uint32_t flags = 0u;
    if (result == 0u)
        flags |= STRONGHOLD_X86_ZF;
    if ((result & 0x80000000u) != 0u)
        flags |= STRONGHOLD_X86_SF;
    if (even_parity8((uint8_t)result))
        flags |= STRONGHOLD_X86_PF;
    return flags;
}

static void update_arithmetic_flags(StrongholdX86CpuState *cpu,
                                    uint32_t mask, uint32_t values)
{
    const uint32_t current = stronghold_x86_eflags_pack(cpu);
    stronghold_x86_eflags_unpack(
        cpu, (current & ~mask) | (values & mask));
}

uint32_t stronghold_x86_add32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right)
{
    const uint64_t wide = (uint64_t)left + (uint64_t)right;
    const uint32_t result = (uint32_t)wide;
    uint32_t flags = arithmetic_szp(result);
    if ((wide >> 32) != 0u)
        flags |= STRONGHOLD_X86_CF;
    if (((left ^ right ^ result) & 0x10u) != 0u)
        flags |= STRONGHOLD_X86_AF;
    if (((~(left ^ right) & (left ^ result)) & 0x80000000u) != 0u)
        flags |= STRONGHOLD_X86_OF;
    if (cpu != NULL)
        update_arithmetic_flags(cpu, STRONGHOLD_X86_ARITH_FLAGS, flags);
    return result;
}

uint32_t stronghold_x86_sub32(StrongholdX86CpuState *cpu,
                              uint32_t left, uint32_t right)
{
    const uint32_t result = left - right;
    uint32_t flags = arithmetic_szp(result);
    if (left < right)
        flags |= STRONGHOLD_X86_CF;
    if (((left ^ right ^ result) & 0x10u) != 0u)
        flags |= STRONGHOLD_X86_AF;
    if ((((left ^ right) & (left ^ result)) & 0x80000000u) != 0u)
        flags |= STRONGHOLD_X86_OF;
    if (cpu != NULL)
        update_arithmetic_flags(cpu, STRONGHOLD_X86_ARITH_FLAGS, flags);
    return result;
}

uint32_t stronghold_x86_logic32(StrongholdX86CpuState *cpu, uint32_t result)
{
    /* x86 logical instructions define CF/OF/SF/ZF/PF but leave AF undefined.
     * Preserve the prior AF value instead of inventing a deterministic clear. */
    const uint32_t defined_flags = STRONGHOLD_X86_CF | STRONGHOLD_X86_PF |
        STRONGHOLD_X86_ZF | STRONGHOLD_X86_SF | STRONGHOLD_X86_OF;
    if (cpu != NULL)
        update_arithmetic_flags(cpu, defined_flags, arithmetic_szp(result));
    return result;
}

uint32_t stronghold_x86_inc32(StrongholdX86CpuState *cpu, uint32_t value)
{
    if (cpu == NULL)
        return value + 1u;
    const uint32_t carry = cpu->cf;
    const uint32_t result = stronghold_x86_add32(cpu, value, 1u);
    cpu->cf = carry;
    cpu->eflags = stronghold_x86_eflags_pack(cpu);
    return result;
}

uint32_t stronghold_x86_dec32(StrongholdX86CpuState *cpu, uint32_t value)
{
    if (cpu == NULL)
        return value - 1u;
    const uint32_t carry = cpu->cf;
    const uint32_t result = stronghold_x86_sub32(cpu, value, 1u);
    cpu->cf = carry;
    cpu->eflags = stronghold_x86_eflags_pack(cpu);
    return result;
}

bool stronghold_x86_condition(const StrongholdX86CpuState *cpu,
                              StrongholdX86Condition condition)
{
    bool cf, pf, zf, sf, of;
    if (cpu == NULL || (unsigned)condition > (unsigned)STRONGHOLD_X86_CC_G)
        return false;
    cf = cpu->cf != 0u;
    pf = cpu->pf != 0u;
    zf = cpu->zf != 0u;
    sf = cpu->sf != 0u;
    of = cpu->of != 0u;
    switch (condition) {
    case STRONGHOLD_X86_CC_O:  return of;
    case STRONGHOLD_X86_CC_NO: return !of;
    case STRONGHOLD_X86_CC_B:  return cf;
    case STRONGHOLD_X86_CC_AE: return !cf;
    case STRONGHOLD_X86_CC_E:  return zf;
    case STRONGHOLD_X86_CC_NE: return !zf;
    case STRONGHOLD_X86_CC_BE: return cf || zf;
    case STRONGHOLD_X86_CC_A:  return !cf && !zf;
    case STRONGHOLD_X86_CC_S:  return sf;
    case STRONGHOLD_X86_CC_NS: return !sf;
    case STRONGHOLD_X86_CC_P:  return pf;
    case STRONGHOLD_X86_CC_NP: return !pf;
    case STRONGHOLD_X86_CC_L:  return sf != of;
    case STRONGHOLD_X86_CC_GE: return sf == of;
    case STRONGHOLD_X86_CC_LE: return zf || (sf != of);
    case STRONGHOLD_X86_CC_G:  return !zf && (sf == of);
    default: return false;
    }
}
