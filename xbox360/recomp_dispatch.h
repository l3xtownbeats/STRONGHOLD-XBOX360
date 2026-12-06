#ifndef STRONGHOLD_RECOMP_DISPATCH_H
#define STRONGHOLD_RECOMP_DISPATCH_H

#include <stddef.h>
#include <stdint.h>

#include "recomp_cpu.h"

typedef void (*StrongholdRecompFunction)(StrongholdX86CpuState *cpu);

typedef struct {
    uint32_t guest_va;
    StrongholdRecompFunction function;
} StrongholdRecompEntry;

typedef struct StrongholdRecompDispatch {
    StrongholdRecompEntry *entries;
    size_t count;
    size_t capacity;
} StrongholdRecompDispatch;

typedef enum {
    STRONGHOLD_RECOMP_DISPATCH_OK = 0,
    STRONGHOLD_RECOMP_DISPATCH_NOT_FOUND,
    STRONGHOLD_RECOMP_DISPATCH_INVALID,
    STRONGHOLD_RECOMP_DISPATCH_FULL,
    STRONGHOLD_RECOMP_DISPATCH_DUPLICATE
} StrongholdRecompDispatchResult;

/* Caller owns the fixed-size entry storage. No heap allocation is performed. */
int stronghold_recomp_dispatch_init(
    StrongholdRecompDispatch *dispatch,
    StrongholdRecompEntry *storage,
    size_t capacity);

StrongholdRecompDispatchResult stronghold_recomp_bind(
    StrongholdRecompDispatch *dispatch,
    uint32_t guest_va,
    StrongholdRecompFunction function);

StrongholdRecompDispatchResult stronghold_recomp_unbind(
    StrongholdRecompDispatch *dispatch,
    uint32_t guest_va);

StrongholdRecompDispatchResult stronghold_recomp_invoke(
    const StrongholdRecompDispatch *dispatch,
    uint32_t guest_va,
    StrongholdX86CpuState *cpu);

/* Dispatch the guest function currently selected by CPU.EIP. */
StrongholdRecompDispatchResult stronghold_recomp_step(
    const StrongholdRecompDispatch *dispatch,
    StrongholdX86CpuState *cpu);

/* Used by pcrecomp-generated CALL/JMP sites. Nested calls are bounded by the
 * CPU dispatch-depth guard and share the same explicit guest CPU context. */
bool stronghold_recomp_dispatch_call(
    StrongholdX86CpuState *cpu,
    uint32_t guest_va);

#endif
