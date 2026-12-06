#ifndef STRONGHOLD_WIN32_SEH_H
#define STRONGHOLD_WIN32_SEH_H

#include <stddef.h>
#include <stdint.h>

#include "recomp_cpu.h"

enum {
    STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES = 128,
    STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET = 0x04u,
    STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET = 0x08u
};

#define STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END UINT32_MAX

typedef enum {
    STRONGHOLD_WIN32_SEH_WALK_OK = 0,
    STRONGHOLD_WIN32_SEH_WALK_INVALID,
    STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION,
    STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN,
    STRONGHOLD_WIN32_SEH_WALK_TOO_DEEP,
    STRONGHOLD_WIN32_SEH_WALK_CAPACITY,
    STRONGHOLD_WIN32_SEH_WALK_STACK_BOUNDS_UNAVAILABLE,
    STRONGHOLD_WIN32_SEH_WALK_FRAME_OUTSIDE_STACK
} StrongholdWin32SehWalkResult;

typedef struct {
    uint32_t guest_va;
    uint32_t next_guest_va;
    uint32_t handler_guest_va;
} StrongholdWin32SehRegistrationRecord;

/*
 * Snapshot the 32-bit x86 FS:[0] registration chain.
 *
 * This is validation/inspection only. It never calls a handler, mutates the
 * chain, fabricates EXCEPTION_RECORD/CONTEXT structures, or performs unwind.
 * The guest NT_TIB must contain a valid StackBase/StackLimit and CPU.ESP
 * inside that stack. Every 8-byte registration record must be wholly inside
 * [StackLimit, StackBase). Records must be aligned with strictly increasing
 * Next pointers, matching the downward-growing x86 stack registration layout.
 *
 * On CAPACITY, *record_count reports the required output size and the caller's
 * buffer is left untouched. On success, records are copied in search order.
 */
StrongholdWin32SehWalkResult stronghold_win32_seh_walk_registration_chain(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehRegistrationRecord *records,
    size_t record_capacity,
    size_t *record_count);

#endif
