#include "recomp_dispatch.h"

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

    for (size_t i = 0u; i < dispatch->count; ++i) {
        if (dispatch->entries[i].guest_va == guest_va)
            return STRONGHOLD_RECOMP_DISPATCH_DUPLICATE;
    }
    if (dispatch->count == dispatch->capacity)
        return STRONGHOLD_RECOMP_DISPATCH_FULL;

    dispatch->entries[dispatch->count].guest_va = guest_va;
    dispatch->entries[dispatch->count].function = function;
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

    for (size_t i = 0u; i < dispatch->count; ++i) {
        if (dispatch->entries[i].guest_va == guest_va) {
            --dispatch->count;
            dispatch->entries[i] = dispatch->entries[dispatch->count];
            return STRONGHOLD_RECOMP_DISPATCH_OK;
        }
    }
    return STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND;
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

    for (size_t i = 0u; i < dispatch->count; ++i) {
        if (dispatch->entries[i].guest_va == guest_va) {
            if (cpu->dispatch_depth >= 1024u) {
                cpu->exception_code = UINT32_C(0xC00000FD); /* stack overflow */
                return STRONGHOLD_RECOMP_DISPATCH_INVALID;
            }
            cpu->dispatch = dispatch;
            ++cpu->dispatch_depth;
            dispatch->entries[i].function(cpu);
            --cpu->dispatch_depth;
            return STRONGHOLD_RECOMP_DISPATCH_OK;
        }
    }
    return STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND;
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
