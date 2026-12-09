#include "recomp_dispatch.h"

#include "guest_memory.h"

#include <string.h>

/* Entries are kept sorted by guest VA. The generated full closure binds 1,559
 * functions and resolves direct calls at runtime; binary search avoids a
 * linear scan for every translated CALL/JMP dispatch. */
static size_t dispatch_lower_bound(
    const StrongholdRecompDispatch *dispatch,
    uint32_t guest_va,
    bool *found)
{
    size_t first = 0u;
    size_t last = dispatch->count;
    while (first < last) {
        const size_t middle = first + (last - first) / 2u;
        if (dispatch->entries[middle].guest_va < guest_va)
            first = middle + 1u;
        else
            last = middle;
    }
    *found = first < dispatch->count &&
             dispatch->entries[first].guest_va == guest_va;
    return first;
}

int stronghold_recomp_dispatch_init(
    StrongholdRecompDispatch *dispatch,
    StrongholdRecompEntry *storage,
    size_t capacity)
{
    if (dispatch == NULL || (capacity != 0u && storage == NULL))
        return 0;
    dispatch->entries = storage;
    dispatch->count = 0u;
    dispatch->capacity = capacity;
    return 1;
}

StrongholdRecompDispatchResult stronghold_recomp_bind(
    StrongholdRecompDispatch *dispatch,
    uint32_t guest_va,
    StrongholdRecompFunction function)
{
    if (dispatch == NULL || function == NULL ||
        dispatch->count > dispatch->capacity ||
        (dispatch->capacity != 0u && dispatch->entries == NULL))
        return STRONGHOLD_RECOMP_DISPATCH_INVALID;

    bool found = false;
    const size_t index = dispatch_lower_bound(dispatch, guest_va, &found);
    if (found)
        return STRONGHOLD_RECOMP_DISPATCH_DUPLICATE;
    if (dispatch->count == dispatch->capacity)
        return STRONGHOLD_RECOMP_DISPATCH_FULL;

    if (index < dispatch->count) {
        memmove(
            &dispatch->entries[index + 1u],
            &dispatch->entries[index],
            (dispatch->count - index) * sizeof(dispatch->entries[0]));
    }
    dispatch->entries[index].guest_va = guest_va;
    dispatch->entries[index].function = function;
    ++dispatch->count;
    return STRONGHOLD_RECOMP_DISPATCH_OK;
}

StrongholdRecompDispatchResult stronghold_recomp_unbind(
    StrongholdRecompDispatch *dispatch,
    uint32_t guest_va)
{
    if (dispatch == NULL || dispatch->count > dispatch->capacity ||
        (dispatch->capacity != 0u && dispatch->entries == NULL))
        return STRONGHOLD_RECOMP_DISPATCH_INVALID;

    bool found = false;
    const size_t index = dispatch_lower_bound(dispatch, guest_va, &found);
    if (!found)
        return STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND;

    if (index + 1u < dispatch->count) {
        memmove(
            &dispatch->entries[index],
            &dispatch->entries[index + 1u],
            (dispatch->count - index - 1u) * sizeof(dispatch->entries[0]));
    }
    --dispatch->count;
    dispatch->entries[dispatch->count] = (StrongholdRecompEntry){0};
    return STRONGHOLD_RECOMP_DISPATCH_OK;
}

StrongholdRecompDispatchResult stronghold_recomp_invoke(
    const StrongholdRecompDispatch *dispatch,
    uint32_t guest_va,
    StrongholdX86CpuState *cpu)
{
    if (dispatch == NULL || cpu == NULL ||
        dispatch->count > dispatch->capacity ||
        (dispatch->capacity != 0u && dispatch->entries == NULL))
        return STRONGHOLD_RECOMP_DISPATCH_INVALID;

    bool found = false;
    const size_t index = dispatch_lower_bound(dispatch, guest_va, &found);
    if (!found)
        return STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND;

    const uint32_t trace_slot =
        cpu->dispatch_trace_total %
        STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
    cpu->dispatch_trace[trace_slot] = guest_va;
    cpu->dispatch_trace_esp_before[trace_slot] = cpu->esp;
    cpu->dispatch_trace_ebp_before[trace_slot] = cpu->ebp;
    cpu->dispatch_trace_eax_before[trace_slot] = cpu->eax;
    cpu->dispatch_trace_ecx_before[trace_slot] = cpu->ecx;
    cpu->dispatch_trace_edx_before[trace_slot] = cpu->edx;
    cpu->dispatch_trace_ebx_before[trace_slot] = cpu->ebx;
    cpu->dispatch_trace_esi_before[trace_slot] = cpu->esi;
    cpu->dispatch_trace_edi_before[trace_slot] = cpu->edi;
    cpu->dispatch_trace_stack_read_mask_before[trace_slot] = 0u;
    const bool capture_call_abi =
        guest_va == UINT32_C(0x00530960) ||
        guest_va == UINT32_C(0x00536003) ||
        guest_va == UINT32_C(0x00543195) ||
        guest_va == UINT32_C(0x00542A3C) ||
        guest_va == UINT32_C(0x00542706) ||
        guest_va == UINT32_C(0x005426E4) ||
        guest_va == UINT32_C(0x0047D010) ||
        guest_va == UINT32_C(0x00464600) ||
        guest_va == UINT32_C(0x00462F00) ||
        guest_va == UINT32_C(0x00462D30) ||
        guest_va == UINT32_C(0x004613A0) ||
        guest_va == UINT32_C(0x00535706) ||
        guest_va == UINT32_C(0x00536990) ||
        guest_va == UINT32_C(0x00536B14) ||
        guest_va == UINT32_C(0x018084D0) ||
        guest_va == UINT32_C(0xF00002F0) ||
        guest_va == UINT32_C(0x0053F2E0) ||
        guest_va == UINT32_C(0x0053F3C9);
    if (capture_call_abi) {
        /* Bounded, address-filtered snapshots only. This keeps the Xenon
         * dispatch fast path free of guest-memory reads for ordinary calls. */
        for (size_t word = 0u;
             word < STRONGHOLD_X86_DISPATCH_TRACE_STACK_WORDS; ++word) {
            uint32_t value = 0u;
            const uint64_t address =
                (uint64_t)cpu->esp + (uint64_t)word * sizeof(uint32_t);
            if (cpu->memory != NULL && address <= UINT32_MAX - 3u &&
                stronghold_guest_read32(
                    cpu->memory, (uint32_t)address, &value)) {
                cpu->dispatch_trace_stack_words_before[trace_slot][word] =
                    value;
                cpu->dispatch_trace_stack_read_mask_before[trace_slot] |=
                    UINT32_C(1) << word;
            } else {
                cpu->dispatch_trace_stack_words_before[trace_slot][word] = 0u;
            }
        }
    }
    if (cpu->dispatch_trace_total != UINT32_MAX)
        ++cpu->dispatch_trace_total;

    if (cpu->dispatch_depth >= STRONGHOLD_X86_MAX_DISPATCH_DEPTH) {
        cpu->dispatch_fault_va = guest_va;
        cpu->dispatch_fault_depth = cpu->dispatch_depth;
        cpu->exception_code = UINT32_C(0xC00000FD); /* dispatch-depth overflow */
        return STRONGHOLD_RECOMP_DISPATCH_INVALID;
    }
    const StrongholdRecompFunction function =
        dispatch->entries[index].function;
    if (function == NULL)
        return STRONGHOLD_RECOMP_DISPATCH_INVALID;

    const uint32_t active_slot =
        cpu->dispatch_depth % STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
    cpu->dispatch_active_trace[active_slot] = guest_va;
    cpu->dispatch = dispatch;
    ++cpu->dispatch_depth;
    function(cpu);
    cpu->dispatch_trace_esp_after[trace_slot] = cpu->esp;
    cpu->dispatch_trace_ebp_after[trace_slot] = cpu->ebp;
    cpu->dispatch_trace_eip_after[trace_slot] = cpu->eip;
    cpu->dispatch_trace_eax_after[trace_slot] =
        cpu->gpr[STRONGHOLD_X86_EAX];
    cpu->dispatch_trace_ecx_after[trace_slot] = cpu->gpr[STRONGHOLD_X86_ECX];
    cpu->dispatch_trace_edx_after[trace_slot] = cpu->gpr[STRONGHOLD_X86_EDX];
    cpu->dispatch_trace_ebx_after[trace_slot] = cpu->gpr[STRONGHOLD_X86_EBX];
    cpu->dispatch_trace_esi_after[trace_slot] = cpu->gpr[STRONGHOLD_X86_ESI];
    cpu->dispatch_trace_edi_after[trace_slot] = cpu->gpr[STRONGHOLD_X86_EDI];
    cpu->dispatch_trace_exception_after[trace_slot] = cpu->exception_code;
    --cpu->dispatch_depth;
    cpu->dispatch_active_trace[active_slot] = 0u;
    return STRONGHOLD_RECOMP_DISPATCH_OK;
}

StrongholdRecompDispatchResult stronghold_recomp_step(
    const StrongholdRecompDispatch *dispatch,
    StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return STRONGHOLD_RECOMP_DISPATCH_INVALID;
    return stronghold_recomp_invoke(dispatch, cpu->eip, cpu);
}

bool stronghold_recomp_dispatch_call(
    StrongholdX86CpuState *cpu,
    uint32_t guest_va)
{
    if (cpu == NULL)
        return false;
    if (cpu->exception_code != 0u)
        return false;

    cpu->eip = guest_va;
    if (cpu->dispatch == NULL) {
        cpu->dispatch_fault_va = guest_va;
        cpu->dispatch_fault_depth = cpu->dispatch_depth;
        cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        return false;
    }

    /*
     * 0x00542706 is an MSVC CRT local cleanup funclet, not an ordinary
     * standalone x86 function. The caller at 0x00542C43 keeps live values in
     * EBX/ESI/EDI across this call; the funclet uses those registers as
     * scratch while sharing the caller's frame. Preserve only this proven
     * nonstandard boundary rather than changing register semantics for the
     * rest of the guest call graph.
     */
    const bool preserve_crt_funclet_registers =
        guest_va == UINT32_C(0x00542706);
    const uint32_t saved_ebx = cpu->ebx;
    const uint32_t saved_esi = cpu->esi;
    const uint32_t saved_edi = cpu->edi;

    const StrongholdRecompDispatchResult result =
        stronghold_recomp_step(cpu->dispatch, cpu);
    if (result != STRONGHOLD_RECOMP_DISPATCH_OK ||
        cpu->exception_code != 0u) {
        /*
         * An unresolved lifted target must never look like a successful
         * guest return. The generated dispatch ABI returns from the current
         * C lift when lookup fails; without an exception this silently skips
         * the remainder of the guest function with its x86 stack frame live.
         * Stop at the exact unresolved target instead of allowing a later,
         * misleading access violation.
         */
        if (cpu->exception_code == 0u) {
            cpu->dispatch_fault_va = guest_va;
            cpu->dispatch_fault_depth = cpu->dispatch_depth;
            cpu->exception_code = STRONGHOLD_X86_STATUS_UNSUPPORTED;
        }
        return false;
    }

    if (preserve_crt_funclet_registers) {
        cpu->ebx = saved_ebx;
        cpu->esi = saved_esi;
        cpu->edi = saved_edi;
    }
    return true;
}
