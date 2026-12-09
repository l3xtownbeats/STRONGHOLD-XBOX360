#ifndef STRONGHOLD_WIN32_SEH_H
#define STRONGHOLD_WIN32_SEH_H

#include <stddef.h>
#include <stdint.h>

#include "recomp_cpu.h"

enum {
    STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES = 128,
    STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET = 0x04u,
    STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET = 0x08u,
    STRONGHOLD_WIN32_SEH_MAX_NESTED_EXCEPTION_RECORDS = 8u,
    STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES = 0x04u,
    /* Reserved non-stack guest VA range, outside the process heap and image. */
    STRONGHOLD_WIN32_SEH_SCRATCH_BASE = 0x01F00000u,
    STRONGHOLD_WIN32_SEH_SCRATCH_SIZE = 0x00010000u,
    STRONGHOLD_WIN32_SEH_HANDLER_STACK_RESERVE_BYTES = 0x00001000u,

    /* MSVC x86 EH3/VC8 metadata layout observed in the locked PE32. */
    STRONGHOLD_WIN32_MSVC_EH_FUNC_INFO_BYTES = 36u,
    STRONGHOLD_WIN32_MSVC_EH_ESTYPE_LIST_BYTES = 8u,
    STRONGHOLD_WIN32_MSVC_EH_UNWIND_MAP_ENTRY_BYTES = 8u,
    STRONGHOLD_WIN32_MSVC_EH_TRY_BLOCK_ENTRY_BYTES = 20u,
    STRONGHOLD_WIN32_MSVC_EH_HANDLER_TYPE_BYTES = 16u,
    STRONGHOLD_WIN32_MSVC_EH_IP_TO_STATE_ENTRY_BYTES = 8u,
    STRONGHOLD_WIN32_MSVC_EH_MAX_STATES = 128u,
    STRONGHOLD_WIN32_MSVC_EH_MAX_TRY_BLOCKS = 64u,
    STRONGHOLD_WIN32_MSVC_EH_MAX_CATCHES = 32u,
    STRONGHOLD_WIN32_MSVC_EH_MAX_IP_TO_STATE_ENTRIES = 2048u,
    STRONGHOLD_WIN32_MSVC_EH_FLAGS_ALLOWED = 0x00000003u,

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
    uint32_t dispatcher_context_guest_va;
    uint32_t stack_base;
    uint32_t stack_limit;
    uint32_t scratch_previous_top;
    uint32_t scratch_top_after;
    uint32_t active;
} StrongholdWin32SehExceptionFrame;

typedef enum {
    STRONGHOLD_WIN32_SEH_FUNC_INFO_OK = 0,
    STRONGHOLD_WIN32_SEH_FUNC_INFO_INVALID,
    STRONGHOLD_WIN32_SEH_FUNC_INFO_ACCESS_VIOLATION,
    STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_MAGIC,
    STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_COUNT,
    STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_POINTER,
    STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_STATE,
    STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_HANDLER,
    STRONGHOLD_WIN32_SEH_FUNC_INFO_UNSUPPORTED_X86_LAYOUT,
    STRONGHOLD_WIN32_SEH_FUNC_INFO_BAD_FLAGS
} StrongholdWin32SehFuncInfoResult;

typedef struct {
    uint32_t guest_va;
    uint32_t magic;
    int32_t max_state;
    uint32_t unwind_map_guest_va;
    uint32_t unwind_map_count;
    uint32_t try_block_map_guest_va;
    uint32_t try_block_count;
    uint32_t ip_to_state_map_guest_va;
    uint32_t ip_to_state_count;
    uint32_t estype_list_guest_va;
    uint32_t estype_list_count;
    uint32_t eh_flags;
    uint32_t total_catch_handlers;
} StrongholdWin32SehFuncInfoSummary;

typedef enum {
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_OK = 0,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_INVALID,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CHAIN_INVALID,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_TARGET_NOT_FOUND,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_TARGET_IP_UNMAPPED,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_INVALID,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_OVERLAP,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_CYCLE,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_EXCEPTION_RECORD_TOO_DEEP,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALL_STACK_UNAVAILABLE,
    STRONGHOLD_WIN32_SEH_UNWIND_PLAN_CALLSITE_UNVERIFIED
} StrongholdWin32SehUnwindPlanResult;

typedef struct {
    uint32_t target_frame_guest_va;
    uint32_t target_ip_guest_va;
    uint32_t exception_record_guest_va;
    uint32_t return_value;
    uint32_t exit_unwind;
    uint32_t frame_count;
    /* Frames are ordered from the current FS:[0] head toward TargetFrame. */
    StrongholdWin32SehRegistrationRecord frames[
        STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES];
} StrongholdWin32SehUnwindPlan;

typedef enum {
    STRONGHOLD_WIN32_SEH_RAISE_REQUEST_OK = 0,
    STRONGHOLD_WIN32_SEH_RAISE_REQUEST_INVALID,
    STRONGHOLD_WIN32_SEH_RAISE_REQUEST_STACK_UNAVAILABLE,
    STRONGHOLD_WIN32_SEH_RAISE_REQUEST_CALLSITE_UNVERIFIED,
    STRONGHOLD_WIN32_SEH_RAISE_REQUEST_PARAMETER_COUNT_INVALID,
    STRONGHOLD_WIN32_SEH_RAISE_REQUEST_PARAMETER_ARRAY_UNMAPPED,
    STRONGHOLD_WIN32_SEH_RAISE_REQUEST_FRAME_FAILED
} StrongholdWin32SehRaiseRequestResult;

typedef struct {
    uint32_t call_guest_va;
    uint32_t return_guest_va;
    uint32_t exception_code;
    uint32_t exception_flags;
    uint32_t parameter_count;
    uint32_t exception_information_guest_va;
    StrongholdWin32SehExceptionFrame frame;
} StrongholdWin32SehRaiseRequest;

typedef enum {
    STRONGHOLD_WIN32_SEH_FRAME_OK = 0,
    STRONGHOLD_WIN32_SEH_FRAME_INVALID,
    STRONGHOLD_WIN32_SEH_FRAME_STACK_BOUNDS,
    STRONGHOLD_WIN32_SEH_FRAME_STACK_OVERFLOW,
    STRONGHOLD_WIN32_SEH_FRAME_MATERIALIZE_FAILED,
    STRONGHOLD_WIN32_SEH_FRAME_STACK_NOT_RESTORED,
    STRONGHOLD_WIN32_SEH_FRAME_STACK_CHANGED,
    STRONGHOLD_WIN32_SEH_FRAME_SCRATCH_UNAVAILABLE,
    STRONGHOLD_WIN32_SEH_FRAME_REGISTRATION_CHAIN_INVALID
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
 * Reserve EXCEPTION_RECORD/CONTEXT/dispatcher metadata in the dedicated
 * guest SEH scratch arena, never in the active x86 stack. Move CPU.ESP below
 * every live FS:[0] registration frame before invoking handlers. The saved
 * CONTEXT retains the pre-exception ESP. Release is LIFO and restores both
 * the original stack pointer and the scratch-arena cursor.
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

/*
 * Build a read-only RtlUnwind plan from the validated FS:[0] chain.
 * For TargetFrame != NULL, the target must be present and is excluded from
 * the frame list; only more recent frames are returned, in unwind order.
 * TargetFrame == 0 means exit-unwind: every registered frame is returned and
 * TargetIp is ignored, matching the Win32 contract. This does not call
 * handlers, mutate FS:[0], change CPU registers, or perform an unwind.
 *
 * A non-null ExceptionRecord must be a complete, aligned x86 EXCEPTION_RECORD
 * with at most 15 parameters and a bounded, acyclic NestedRecord chain.
 * The output plan is only written on success.
 */
StrongholdWin32SehUnwindPlanResult
stronghold_win32_seh_build_unwind_plan(
    StrongholdX86CpuState *cpu,
    uint32_t target_frame_guest_va,
    uint32_t target_ip_guest_va,
    uint32_t exception_record_guest_va,
    uint32_t return_value,
    StrongholdWin32SehUnwindPlan *plan);

/*
 * Decode the four stdcall RtlUnwind arguments at the current guest ESP,
 * verify the return address and CALL rel32 against one of the three observed
 * original-PE callsites and its 0x0054E296 import thunk, then build the plan.
 * This is request validation only; it does not execute a handler or adjust ESP.
 */
StrongholdWin32SehUnwindPlanResult
stronghold_win32_seh_build_unwind_plan_from_call_stack(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehUnwindPlan *plan);

/*
 * Decode the four stdcall RaiseException arguments from the guest call stack.
 * Only the two byte-verified KERNEL32!RaiseException callsites in the locked
 * Stronghold PE are accepted. Parameter DWORDs are copied into a bounded
 * EXCEPTION_RECORD/CONTEXT scratch frame on the guest stack. This prepares
 * exception state only; it does not search or invoke handlers.
 */
StrongholdWin32SehRaiseRequestResult
stronghold_win32_seh_build_raise_request_from_call_stack(
    StrongholdX86CpuState *cpu,
    StrongholdWin32SehRaiseRequest *request);

/*
 * Validate an MSVC x86 EH3/VC8 FuncInfo graph using the verified 32-byte
 * descriptor and its UnwindMap, TryBlockMap, HandlerType, and IP-to-state
 * arrays. This is metadata validation only: it does not execute catch or
 * unwind funclets and does not claim other compiler-version layouts.
 */
StrongholdWin32SehFuncInfoResult
stronghold_win32_seh_validate_func_info(
    const StrongholdX86CpuState *cpu,
    uint32_t func_info_guest_va,
    StrongholdWin32SehFuncInfoSummary *summary);


/* Guest language-handler invocation: x86 EXCEPTION_DISPOSITION values. */
enum {
    STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_EXECUTION = 0,
    STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH = 1,
    STRONGHOLD_WIN32_SEH_DISPOSITION_NESTED_EXCEPTION = 2,
    STRONGHOLD_WIN32_SEH_DISPOSITION_COLLIDED_UNWIND = 3,
    STRONGHOLD_WIN32_SEH_HANDLER_RETURN_SENTINEL = 0xFFFFFEE0u
};

typedef enum {
    STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK = 0,
    STRONGHOLD_WIN32_SEH_HANDLER_CALL_INVALID,
    STRONGHOLD_WIN32_SEH_HANDLER_CALL_STACK_BOUNDS,
    STRONGHOLD_WIN32_SEH_HANDLER_CALL_MEMORY,
    STRONGHOLD_WIN32_SEH_HANDLER_CALL_DISPATCH_FAILED,
    STRONGHOLD_WIN32_SEH_HANDLER_CALL_BAD_RETURN,
    STRONGHOLD_WIN32_SEH_HANDLER_CALL_UNSUPPORTED_HANDLER
} StrongholdWin32SehHandlerCallResult;

typedef struct {
    uint32_t sequence;
    uint32_t handler_guest_va;
    uint32_t exception_record_guest_va;
    uint32_t establisher_frame_guest_va;
    uint32_t context_guest_va;
    uint32_t dispatcher_context_guest_va;
    uint32_t frame_next_guest_va;
    uint32_t frame_handler_field_guest_va;
    uint32_t frame_cookie_guest_va;
    uint32_t frame_state_guest_va;
    /* EH3 0x0053F3E0 cookie-protected scope pointer probe. */
    uint32_t eh3_cookie_global_value;
    uint32_t eh3_decoded_scope_pointer;
    uint32_t eh3_scope_pointer_value;
    uint32_t eh3_cookie_global_readable;
    uint32_t eh3_scope_pointer_mapped;
    uint32_t eh3_scope_pointer_readable;
    uint32_t stack_base;
    uint32_t stack_limit;
    uint32_t old_sp;
    uint32_t call_sp;
    int32_t frame_minimum_offset;
    int32_t frame_maximum_offset_exclusive;
    uint32_t dispatch_status;
    uint32_t return_eip;
    uint32_t return_esp;
    uint32_t return_eax;
    uint32_t exception_code;
    uint32_t disposition;
    uint32_t returned_to_sentinel;
    uint32_t stack_balanced;
    /* Captured before CPU rollback when a translated guest handler faults. */
    uint32_t fault_eip;
    uint32_t fault_esp;
    uint32_t fault_eax;
    uint32_t fault_ebx;
    uint32_t fault_ecx;
    uint32_t fault_edx;
    uint32_t fault_esi;
    uint32_t fault_edi;
    uint32_t fault_ebp;
} StrongholdWin32SehHandlerDiagnostic;

typedef enum {
    STRONGHOLD_WIN32_SEH_SEARCH_OK = 0,
    STRONGHOLD_WIN32_SEH_SEARCH_INVALID,
    STRONGHOLD_WIN32_SEH_SEARCH_CHAIN_FAILED,
    STRONGHOLD_WIN32_SEH_SEARCH_HANDLER_FAILED,
    STRONGHOLD_WIN32_SEH_SEARCH_UNSUPPORTED_DISPOSITION,
    STRONGHOLD_WIN32_SEH_SEARCH_BAD_DISPOSITION
} StrongholdWin32SehSearchResult;

typedef struct {
    uint32_t disposition;
    uint32_t handler_guest_va;
    uint32_t registration_guest_va;
    uint32_t frames_examined;
} StrongholdWin32SehSearchSummary;

/*
 * Invoke one translated x86 frame handler using the standard four-argument
 * ABI: EXCEPTION_RECORD*, EstablisherFrame, CONTEXT*, DispatcherContext*.
 * The locked PE also reads EstablisherFrame as a fifth stack slot at
 * [ESP+0x14] in handler 0x00549C68, so the dispatcher writes that compatibility
 * slot with the same frame pointer. The complete cookie/metadata range used by
 * the PE handlers is checked against guest memory and NT_TIB stack bounds.
 * CPU state is restored afterwards; guest writes and disposition are retained.
 */
/* Snapshot the most recent handler invocation for crash diagnostics. */
bool stronghold_win32_seh_get_last_handler_diagnostic(
    StrongholdWin32SehHandlerDiagnostic *diagnostic);

/*
 * Resolve the compiler EstablisherFrame from an FS:[0] registration record.
 * Only byte-verified handler/prologue layouts receive a non-zero adjustment.
 */
bool stronghold_win32_seh_resolve_establisher_frame(
    uint32_t handler_guest_va,
    uint32_t registration_guest_va,
    uint32_t *establisher_frame_guest_va);

StrongholdWin32SehHandlerCallResult
stronghold_win32_seh_invoke_guest_handler(
    StrongholdX86CpuState *cpu,
    uint32_t handler_guest_va,
    uint32_t exception_record_guest_va,
    uint32_t establisher_frame_guest_va,
    uint32_t context_guest_va,
    uint32_t dispatcher_context_guest_va,
    uint32_t *disposition);

/* Invoke a one-argument WINAPI/stdcall guest callback through lifted dispatch.
 * The callback receives argument_guest_va at [ESP+4], must return with RET 4,
 * and must return to the private SEH sentinel. CPU state is restored. */
StrongholdWin32SehHandlerCallResult
stronghold_win32_seh_invoke_guest_stdcall1(
    StrongholdX86CpuState *cpu,
    uint32_t callback_guest_va,
    uint32_t argument_guest_va,
    uint32_t *return_value);

/*
 * Search the validated FS:[0] registration chain in frame order. Supports
 * only ExceptionContinueExecution and ExceptionContinueSearch. Nested and
 * collided dispositions are returned as explicit unsupported failures.
 * The summary is written only on success.
 */
StrongholdWin32SehSearchResult
stronghold_win32_seh_dispatch_search(
    StrongholdX86CpuState *cpu,
    uint32_t exception_record_guest_va,
    uint32_t context_guest_va,
    uint32_t dispatcher_context_guest_va,
    StrongholdWin32SehSearchSummary *summary);

/*
 * Restore the x86 registers represented by the project's CONTEXT flags from
 * guest memory. Floating-point/debug state remains untouched and unadvertised.
 * EIP must be mapped and ESP must remain inside the active NT_TIB stack.
 */
bool stronghold_win32_seh_restore_guest_context(
    StrongholdX86CpuState *cpu,
    uint32_t context_guest_va);


#endif
