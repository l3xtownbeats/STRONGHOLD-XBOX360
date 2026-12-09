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

    if (guest_va == UINT32_C(0x00536003) ||
        guest_va == UINT32_C(0x00543195) ||
        guest_va == UINT32_C(0x00542A3C)) {
        if (cpu->dispatch_probe_count <
            STRONGHOLD_X86_DISPATCH_PROBE_CAPACITY) {
            StrongholdX86DispatchProbe *const probe =
                &cpu->dispatch_probes[cpu->dispatch_probe_count++];
            probe->guest_va = guest_va;
            probe->esp = cpu->esp;
            probe->ebp = cpu->ebp;
            memcpy(probe->gpr, cpu->gpr, sizeof(probe->gpr));
            probe->stack_read_mask = 0u;
            probe->ebp_frame_read_mask = 0u;
            for (size_t word = 0u;
                 word < STRONGHOLD_X86_DISPATCH_PROBE_STACK_WORDS; ++word) {
                /* At a CALL target, ESP points to the return address. The
                 * actual arguments therefore begin at ESP+4, independent
                 * of whether the callee establishes its own EBP frame. */
                const uint64_t entry_address = (uint64_t)cpu->esp +
                    sizeof(uint32_t) +
                    (uint64_t)word * sizeof(uint32_t);
                uint32_t value = 0u;
                if (entry_address <= UINT32_MAX - 3u && cpu->memory != NULL &&
                    stronghold_guest_read32(
                        cpu->memory, (uint32_t)entry_address, &value)) {
                    probe->stack_words[word] = value;
                    probe->stack_read_mask |= UINT32_C(1) << word;
                } else {
                    probe->stack_words[word] = 0u;
                }

                /* Keep the EBP-relative view separately. The PE contains
                 * CRT helper entries that intentionally reuse a caller's
                 * frame, so EBP+8 can carry different, equally useful data. */
                const uint64_t frame_address = (uint64_t)cpu->ebp + 8u +
                    (uint64_t)word * sizeof(uint32_t);
                value = 0u;
                if (frame_address <= UINT32_MAX - 3u && cpu->memory != NULL &&
                    stronghold_guest_read32(
                        cpu->memory, (uint32_t)frame_address, &value)) {
                    probe->ebp_frame_words[word] = value;
                    probe->ebp_frame_read_mask |= UINT32_C(1) << word;
                } else {
                    probe->ebp_frame_words[word] = 0u;
                }
            }
        }
    }
    cpu->dispatch_trace[trace_slot] = guest_va;
    cpu->dispatch_trace_esp_before[trace_slot] = cpu->esp;
    cpu->dispatch_trace_ebp_before[trace_slot] = cpu->ebp;
    cpu->dispatch_trace_stack_read_mask_before[trace_slot] = 0u;
    if (guest_va == UINT32_C(0x0053F2E0)) {
        /* Targeted null-guard probe only; do not add guest-memory reads to the
         * normal dispatch fast path on Xenon. */
        for (size_t word = 0u; word < 3u; ++word) {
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
    if (cpu == NULL || cpu->dispatch == NULL || cpu->exception_code != 0u)
        return false;
    cpu->eip = guest_va;
    return stronghold_recomp_step(cpu->dispatch, cpu) ==
               STRONGHOLD_RECOMP_DISPATCH_OK &&
           cpu->exception_code == 0u;
}
