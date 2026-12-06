#ifndef STRONGHOLD_WIN32_SEH_H
#define STRONGHOLD_WIN32_SEH_H

#include <stddef.h>
#include <stdint.h>

#include "recomp_cpu.h"

enum {
    STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES = 128,
    STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET = 0x04u,
    STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET = 0x08u,

    /* 32-bit Windows x86 ABI sizes/layout. */
    STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES = 0x50u,
    STRONGHOLD_WIN32_X86_CONTEXT_BYTES = 0x2CCu,
    STRONGHOLD_WIN32_EXCEPTION_MAXIMUM_PARAMETERS = 15u,
    STRONGHOLD_WIN32_X86_CONTEXT_FLAGS_OFFSET = 0x00u,
    STRONGHOLD_WIN32_X86_CONTEXT_SEG_GS_OFFSET = 0x8Cu,
    STRONGHOLD_WIN32_X86_CONTEXT_SEG_FS_OFFSET = 0x90u,
    STRONGHOLD_WIN32_X86_CONTEXT_SEG_ES_OFFSET = 0x94u,
    STRONGHOLD_WIN32_X86_CONTEXT_SEG_DS_OFFSET = 0x98u,
    STRONGHOLD_WIN32_X86_CONTEXT_EDI_OFFSET = 0x9Cu,
    STRONGHOLD_WIN32_X86_CONTEXT_ESI_OFFSET = 0xA0u,
    STRONGHOLD_WIN32_X86_CONTEXT_EBX_OFFSET = 0xA4u,
    STRONGHOLD_WIN32_X86_CONTEXT_EDX_OFFSET = 0xA8u,
    STRONGHOLD_WIN32_X86_CONTEXT_ECX_OFFSET = 0xACu,
    STRONGHOLD_WIN32_X86_CONTEXT_EAX_OFFSET = 0xB0u,
    STRONGHOLD_WIN32_X86_CONTEXT_EBP_OFFSET = 0xB4u,
    STRONGHOLD_WIN32_X86_CONTEXT_EIP_OFFSET = 0xB8u,
    STRONGHOLD_WIN32_X86_CONTEXT_SEG_CS_OFFSET = 0xBCu,
    STRONGHOLD_WIN32_X86_CONTEXT_EFLAGS_OFFSET = 0xC0u,
    STRONGHOLD_WIN32_X86_CONTEXT_ESP_OFFSET = 0xC4u,
    STRONGHOLD_WIN32_X86_CONTEXT_SEG_SS_OFFSET = 0xC8u,
    STRONGHOLD_WIN32_X86_CONTEXT_EXTENDED_OFFSET = 0xCCu
};

#define STRONGHOLD_WIN32_X86_CONTEXT_I386 UINT32_C(0x00010000)
#define STRONGHOLD_WIN32_X86_CONTEXT_CONTROL UINT32_C(0x00000001)
#define STRONGHOLD_WIN32_X86_CONTEXT_INTEGER UINT32_C(0x00000002)
#define STRONGHOLD_WIN32_X86_CONTEXT_SEGMENTS UINT32_C(0x00000004)
#define STRONGHOLD_WIN32_X86_CONTEXT_GUEST_FLAGS \
    (STRONGHOLD_WIN32_X86_CONTEXT_I386 | STRONGHOLD_WIN32_X86_CONTEXT_CONTROL | \
     STRONGHOLD_WIN32_X86_CONTEXT_INTEGER | STRONGHOLD_WIN32_X86_CONTEXT_SEGMENTS)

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

typedef struct {
    uint32_t original_esp;
    uint32_t handler_esp;
    uint32_t exception_record_guest_va;
    uint32_t context_guest_va;
    uint32_t stack_base;
    uint32_t stack_limit;
    uint32_t active;
} StrongholdWin32SehExceptionFrame;

typedef enum {
    STRONGHOLD_WIN32_SEH_FRAME_OK = 0,
    STRONGHOLD_WIN32_SEH_FRAME_INVALID,
    STRONGHOLD_WIN32_SEH_FRAME_STACK_BOUNDS,
    STRONGHOLD_WIN32_SEH_FRAME_STACK_OVERFLOW,
    STRONGHOLD_WIN32_SEH_FRAME_MATERIALIZE_FAILED,
    STRONGHOLD_WIN32_SEH_FRAME_STACK_NOT_RESTORED,
    STRONGHOLD_WIN32_SEH_FRAME_STACK_CHANGED
} StrongholdWin32SehFrameResult;

typedef enum {
    STRONGHOLD_WIN32_SEH_MATERIALIZE_OK = 0,
    STRONGHOLD_WIN32_SEH_MATERIALIZE_INVALID,
    STRONGHOLD_WIN32_SEH_MATERIALIZE_ACCESS_VIOLATION,
    STRONGHOLD_WIN32_SEH_MATERIALIZE_OVERLAP
} StrongholdWin32SehMaterializeResult;

/*
 * Serialize a standard x86 EXCEPTION_RECORD and CONTEXT into caller-provided
 * guest memory. CONTEXT flags advertise CONTROL|INTEGER|SEGMENTS only;
 * floating-point/debug state is deliberately not claimed. This is structure
 * materialization only: it does not search/invoke handlers or unwind.
 *
 * exception_address is explicit because the RaiseException call instruction
 * address cannot be inferred safely from the post-CALL guest EIP.
 */
StrongholdWin32SehMaterializeResult
stronghold_win32_seh_materialize_exception_state(
    StrongholdX86CpuState *cpu,
    uint32_t exception_record_guest_va,
    uint32_t context_guest_va,
    uint32_t exception_code,
    uint32_t exception_flags,
    uint32_t nested_record_guest_va,
    uint32_t exception_address,
    uint32_t parameter_count,
    const uint32_t *exception_information);

/*
 * Reserve an x86 exception record and CONTEXT in unused guest stack space
 * below the current ESP. CPU.ESP is moved to the bottom of the two objects so
 * subsequent handler calls grow below them. The saved CONTEXT contains the
 * pre-reservation ESP. Release is permitted only after the handler stack has
 * returned exactly to handler_esp and the TIB bounds remain unchanged.
 */
StrongholdWin32SehFrameResult
stronghold_win32_seh_prepare_exception_frame(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehExceptionFrame *frame,
    uint32_t exception_code,
    uint32_t exception_flags,
    uint32_t nested_record_guest_va,
    uint32_t exception_address,
    uint32_t parameter_count,
    const uint32_t *exception_information);

StrongholdWin32SehFrameResult
stronghold_win32_seh_release_exception_frame(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehExceptionFrame *frame);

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
