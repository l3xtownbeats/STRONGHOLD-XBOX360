#include "win32_seh.h"

#include <string.h>

#include "guest_memory.h"
#include "recomp_dispatch.h"

static StrongholdWin32SehHandlerDiagnostic last_handler_diagnostic;
static uint32_t last_handler_diagnostic_sequence;

bool stronghold_win32_seh_get_last_handler_diagnostic(
    StrongholdWin32SehHandlerDiagnostic *diagnostic)
{
    if (diagnostic == NULL ||
        last_handler_diagnostic.sequence == 0u)
        return false;
    *diagnostic = last_handler_diagnostic;
    return true;
}

static bool read_u32(
    const StrongholdGuestMemory *memory,
    uint32_t address,
    uint32_t *value)
{
    return memory != NULL && value != NULL &&
        stronghold_guest_read32(memory, address, value);
}


/*
 * Per-frame cookie probe ranges for the 40 verified EH3 handler stubs in the
 * locked Stronghold HD PE32 (SHA-256
 * 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0).
 *
 * The range is [EstablisherFrame + minimum_offset,
 *               EstablisherFrame + maximum_offset_exclusive).
 * It covers every EDX-relative LEA/load in each stub before its tail-jump to
 * the common frame handler. The three directly-installed local handlers are
 * included separately. Unknown handler entrypoints are never invoked.
 */
typedef struct {
    uint32_t handler_guest_va;
    int32_t minimum_offset;
    int32_t maximum_offset_exclusive;
} StrongholdSehHandlerFrameRange;

static const StrongholdSehHandlerFrameRange verified_handler_frame_ranges[] = {
    /* 0x0053F3E0: local CRT handler registered by push-immediate at 0x0053F384.
     * It reads frame fields at +0x08/+0x0C and writes state at -0x04. */
    { UINT32_C(0x0053F3E0), -0x04, 0x10 },
    { UINT32_C(0x00540FA4),  0x08,  0x18 },
    { UINT32_C(0x00549C68), -0x04,  0x2C },
    { UINT32_C(0x0054E2AB), -0x18, -0x10 },
    { UINT32_C(0x0054E2D0), -0x1C,  0x10 },
    { UINT32_C(0x0054E324), -0x18, -0x10 },
    { UINT32_C(0x0054E348), -0x54,  0x00 },
    { UINT32_C(0x0054E378), -0x3C,  0x00 },
    { UINT32_C(0x0054E3A8), -0x0C, -0x04 },
    { UINT32_C(0x0054E3D8), -0x44,  0x00 },
    { UINT32_C(0x0054E43C), -0x54, -0x4C },
    { UINT32_C(0x0054E468), -0x10, -0x08 },
    { UINT32_C(0x0054E49B), -0x98,  0x00 },
    { UINT32_C(0x0054E4DB), -0x08,  0x00 },
    { UINT32_C(0x0054E518), -0x8C, -0x84 },
    { UINT32_C(0x0054E550), -0x54,  0x00 },
    { UINT32_C(0x0054E590), -0x54,  0x00 },
    { UINT32_C(0x0054E5D0), -0x54,  0x00 },
    { UINT32_C(0x0054E608), -0x0C, -0x04 },
    { UINT32_C(0x0054E638), -0x28, -0x20 },
    { UINT32_C(0x0054E66B), -0x84,  0x00 },
    { UINT32_C(0x0054E6B6), -0x270, 0x00 },
    { UINT32_C(0x0054E6FB), -0x0C, -0x04 },
    { UINT32_C(0x0054E728), -0x18, -0x10 },
    { UINT32_C(0x0054E75B), -0x08,  0x00 },
    { UINT32_C(0x0054E788), -0x10, -0x08 },
    { UINT32_C(0x0054E7B0), -0x14,  0x10 },
    { UINT32_C(0x0054E7D8), -0x28, -0x20 },
    { UINT32_C(0x0054E808), -0x10, -0x08 },
    { UINT32_C(0x0054E838), -0x0C, -0x04 },
    { UINT32_C(0x0054E870), -0x24,  0x10 },
    { UINT32_C(0x0054E8C2), -0x1C, -0x14 },
    { UINT32_C(0x0054E904), -0x4EC, 0x00 },
    { UINT32_C(0x0054E950), -0x50,  0x00 },
    { UINT32_C(0x0054E980), -0x14,  0x10 },
    { UINT32_C(0x0054E9A3), -0x14,  0x10 },
    { UINT32_C(0x0054E9D1), -0x14,  0x10 },
    { UINT32_C(0x0054E9FE), -0x18,  0x10 },
    { UINT32_C(0x0054EA21), -0x14,  0x10 },
    { UINT32_C(0x0054EA44), -0x54,  0x10 },
    { UINT32_C(0x0054EA67), -0x14,  0x10 },
    { UINT32_C(0x0054EA8A), -0x54,  0x10 },
    { UINT32_C(0x0054EAA5), -0x14,  0x10 }
};

static const StrongholdSehHandlerFrameRange *find_verified_handler_frame_range(
    uint32_t handler_guest_va)
{
    for (size_t i = 0u;
         i < sizeof(verified_handler_frame_ranges) /
             sizeof(verified_handler_frame_ranges[0]);
         ++i) {
        if (verified_handler_frame_ranges[i].handler_guest_va ==
            handler_guest_va)
            return &verified_handler_frame_ranges[i];
    }
    return NULL;
}

static bool stronghold_seh_handler_is_registered(
    const StrongholdX86CpuState *cpu, uint32_t handler_guest_va)
{
    if (cpu == NULL || cpu->dispatch == NULL ||
        cpu->dispatch->entries == NULL)
        return false;
    for (size_t i = 0u; i < cpu->dispatch->count; ++i) {
        if (cpu->dispatch->entries[i].guest_va == handler_guest_va &&
            cpu->dispatch->entries[i].function != NULL)
            return true;
    }
    return false;
}

StrongholdWin32SehHandlerCallResult
stronghold_win32_seh_invoke_guest_handler(
    StrongholdX86CpuState *cpu,
    uint32_t handler_guest_va,
    uint32_t exception_record_guest_va,
    uint32_t establisher_frame_guest_va,
    uint32_t context_guest_va,
    uint32_t dispatcher_context_guest_va,
    uint32_t *disposition)
{
    uint32_t stack_base = 0u;
    uint32_t stack_limit = 0u;
    uint32_t call_sp = 0u;
    uint32_t old_sp = 0u;
    uint32_t result = 0u;
    const StrongholdSehHandlerFrameRange *frame_range = NULL;
    const uint32_t return_sentinel =
        STRONGHOLD_WIN32_SEH_HANDLER_RETURN_SENTINEL;
    StrongholdX86CpuState saved_cpu;

    memset(&last_handler_diagnostic, 0,
           sizeof(last_handler_diagnostic));
    last_handler_diagnostic.sequence =
        ++last_handler_diagnostic_sequence;
    last_handler_diagnostic.dispatch_status =
        STRONGHOLD_WIN32_SEH_HANDLER_CALL_INVALID;
    last_handler_diagnostic.handler_guest_va = handler_guest_va;
    last_handler_diagnostic.exception_record_guest_va =
        exception_record_guest_va;
    last_handler_diagnostic.establisher_frame_guest_va =
        establisher_frame_guest_va;
    last_handler_diagnostic.context_guest_va = context_guest_va;
    last_handler_diagnostic.dispatcher_context_guest_va =
        dispatcher_context_guest_va;

    if (cpu == NULL || cpu->memory == NULL || cpu->dispatch == NULL ||
        disposition == NULL || handler_guest_va == 0u ||
        exception_record_guest_va == 0u || establisher_frame_guest_va == 0u ||
        context_guest_va == 0u ||
        (dispatcher_context_guest_va != 0u &&
         (dispatcher_context_guest_va & 3u) != 0u) ||
        cpu->exception_code != 0u)
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_INVALID;

    if (!stronghold_guest_memory_contains(cpu->memory, handler_guest_va, 1u) ||
        !stronghold_guest_memory_contains(
            cpu->memory, exception_record_guest_va,
            STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES) ||
        !stronghold_guest_memory_contains(
            cpu->memory, establisher_frame_guest_va, 2u * sizeof(uint32_t)) ||
        !stronghold_guest_memory_contains(
            cpu->memory, context_guest_va, STRONGHOLD_WIN32_X86_CONTEXT_BYTES) ||
        (dispatcher_context_guest_va != 0u &&
         !stronghold_guest_memory_contains(
            cpu->memory, dispatcher_context_guest_va,
            STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES)))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_MEMORY;

    if (cpu->fs_base == 0u ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET, &stack_base) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET, &stack_limit))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_STACK_BOUNDS;

    frame_range = find_verified_handler_frame_range(handler_guest_va);
    StrongholdSehHandlerFrameRange synthetic_range = {
        handler_guest_va, 0x00, 0x30
    };
    if (frame_range == NULL) {
        /*
         * Synthetic host regression handlers are accepted only when they are
         * actually registered in this guest dispatch table. They never inherit
         * PE cookie metadata; their frame access is bounded to [Frame, Frame+0x30).
         */
        if (!stronghold_seh_handler_is_registered(cpu, handler_guest_va))
            return STRONGHOLD_WIN32_SEH_HANDLER_CALL_UNSUPPORTED_HANDLER;
        frame_range = &synthetic_range;
    }

    old_sp = cpu->gpr[STRONGHOLD_X86_ESP];
    last_handler_diagnostic.stack_base = stack_base;
    last_handler_diagnostic.stack_limit = stack_limit;
    last_handler_diagnostic.old_sp = old_sp;
    last_handler_diagnostic.frame_minimum_offset =
        frame_range->minimum_offset;
    last_handler_diagnostic.frame_maximum_offset_exclusive =
        frame_range->maximum_offset_exclusive;
    (void)stronghold_guest_read32(
        cpu->memory, establisher_frame_guest_va,
        &last_handler_diagnostic.frame_next_guest_va);
    (void)stronghold_guest_read32(
        cpu->memory, establisher_frame_guest_va + 4u,
        &last_handler_diagnostic.frame_handler_field_guest_va);
    (void)stronghold_guest_read32(
        cpu->memory, establisher_frame_guest_va + 8u,
        &last_handler_diagnostic.frame_cookie_guest_va);
    (void)stronghold_guest_read32(
        cpu->memory, establisher_frame_guest_va + 12u,
        &last_handler_diagnostic.frame_state_guest_va);
    /*
     * EH3 handler 0x0053F3E0 executes:
     *   ESI = *(uint32_t *)(EstablisherFrame + 8) ^ *(uint32_t *)0x0063E8C0;
     *   EAX = *(uint32_t *)ESI;
     * Snapshot those exact values without changing guest state or weakening
     * the cookie check. This distinguishes a bad frame/cookie from an unmapped
     * decoded scope pointer in the Xenia fault report.
     */
    if (handler_guest_va == UINT32_C(0x0053F3E0)) {
        uint32_t cookie = 0u;
        uint32_t scope_pointer_value = 0u;
        const bool cookie_readable = stronghold_guest_read32(
            cpu->memory, UINT32_C(0x0063E8C0), &cookie);
        last_handler_diagnostic.eh3_cookie_global_readable =
            cookie_readable ? 1u : 0u;
        if (cookie_readable) {
            const uint32_t scope_pointer =
                last_handler_diagnostic.frame_cookie_guest_va ^ cookie;
            last_handler_diagnostic.eh3_cookie_global_value = cookie;
            last_handler_diagnostic.eh3_decoded_scope_pointer =
                scope_pointer;
            const bool scope_mapped = stronghold_guest_memory_contains(
                cpu->memory, scope_pointer, sizeof(uint32_t));
            last_handler_diagnostic.eh3_scope_pointer_mapped =
                scope_mapped ? 1u : 0u;
            if (scope_mapped) {
                const bool scope_readable = stronghold_guest_read32(
                    cpu->memory, scope_pointer, &scope_pointer_value);
                last_handler_diagnostic.eh3_scope_pointer_readable =
                    scope_readable ? 1u : 0u;
                if (scope_readable)
                    last_handler_diagnostic.eh3_scope_pointer_value =
                        scope_pointer_value;
            }
        }
    }
    enum {
        HandlerCallFrameBytes = 6u * sizeof(uint32_t)
    };
    const int64_t establisher_start =
        (int64_t)(uint64_t)establisher_frame_guest_va +
        (int64_t)frame_range->minimum_offset;
    const int64_t establisher_end =
        (int64_t)(uint64_t)establisher_frame_guest_va +
        (int64_t)frame_range->maximum_offset_exclusive;
    if (stack_limit == 0u || stack_base <= stack_limit ||
        old_sp < stack_limit || old_sp > stack_base ||
        (uint64_t)old_sp <
            (uint64_t)stack_limit + HandlerCallFrameBytes ||
        establisher_start < (int64_t)stack_limit ||
        establisher_end > (int64_t)(uint64_t)stack_base ||
        establisher_start < 0 ||
        establisher_end <= establisher_start ||
        establisher_end > INT64_C(0x100000000) ||
        !stronghold_guest_memory_contains(
            cpu->memory, (uint32_t)establisher_start,
            (size_t)(establisher_end - establisher_start)))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_STACK_BOUNDS;

    call_sp = old_sp - HandlerCallFrameBytes;
    last_handler_diagnostic.call_sp = call_sp;
    if (call_sp < stack_limit ||
        !stronghold_guest_memory_contains(
            cpu->memory, call_sp, HandlerCallFrameBytes))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_STACK_BOUNDS;

    /*
     * Four public ABI arguments plus the locked PE's frame-cookie slot.
     * Handler 0x00549C68 reads [ESP+0x14] and validates [Frame-4] ^ Frame;
     * provide the same EstablisherFrame there instead of stale caller data.
     */
    if (!stronghold_guest_write32(cpu->memory, call_sp, return_sentinel) ||
        !stronghold_guest_write32(
            cpu->memory, call_sp + 4u, exception_record_guest_va) ||
        !stronghold_guest_write32(
            cpu->memory, call_sp + 8u, establisher_frame_guest_va) ||
        !stronghold_guest_write32(
            cpu->memory, call_sp + 12u, context_guest_va) ||
        !stronghold_guest_write32(
            cpu->memory, call_sp + 16u, dispatcher_context_guest_va) ||
        !stronghold_guest_write32(
            cpu->memory, call_sp + 20u, establisher_frame_guest_va))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_MEMORY;

    saved_cpu = *cpu;
    cpu->gpr[STRONGHOLD_X86_ESP] = call_sp;
    if (!stronghold_recomp_dispatch_call(cpu, handler_guest_va)) {
        const uint32_t exception_code = cpu->exception_code;
        last_handler_diagnostic.fault_eip = cpu->eip;
        last_handler_diagnostic.fault_esp = cpu->gpr[STRONGHOLD_X86_ESP];
        last_handler_diagnostic.fault_eax = cpu->gpr[STRONGHOLD_X86_EAX];
        last_handler_diagnostic.fault_ebx = cpu->gpr[STRONGHOLD_X86_EBX];
        last_handler_diagnostic.fault_ecx = cpu->gpr[STRONGHOLD_X86_ECX];
        last_handler_diagnostic.fault_edx = cpu->gpr[STRONGHOLD_X86_EDX];
        last_handler_diagnostic.fault_esi = cpu->gpr[STRONGHOLD_X86_ESI];
        last_handler_diagnostic.fault_edi = cpu->gpr[STRONGHOLD_X86_EDI];
        last_handler_diagnostic.fault_ebp = cpu->gpr[STRONGHOLD_X86_EBP];
        last_handler_diagnostic.dispatch_status =
            STRONGHOLD_WIN32_SEH_HANDLER_CALL_DISPATCH_FAILED;
        last_handler_diagnostic.return_eip = cpu->eip;
        last_handler_diagnostic.return_esp =
            cpu->gpr[STRONGHOLD_X86_ESP];
        last_handler_diagnostic.return_eax =
            cpu->gpr[STRONGHOLD_X86_EAX];
        last_handler_diagnostic.exception_code = exception_code;
        *cpu = saved_cpu;
        if (exception_code != 0u)
            cpu->exception_code = exception_code;
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_DISPATCH_FAILED;
    }

    result = cpu->gpr[STRONGHOLD_X86_EAX];
    const bool returned_to_sentinel = cpu->eip == return_sentinel;
    /*
     * Locked PE frame handlers use plain RET, but the generic guest-handler
     * ABI regression suite also exercises cdecl and stdcall cleanup variants.
     * Accept only the three byte-precise stack endpoints represented by that
     * bounded five-DWORD call frame: RET, RET 16 and RET 20.
     */
    const bool stack_balanced =
        cpu->gpr[STRONGHOLD_X86_ESP] == call_sp + sizeof(uint32_t) ||
        cpu->gpr[STRONGHOLD_X86_ESP] == call_sp + 5u * sizeof(uint32_t) ||
        cpu->gpr[STRONGHOLD_X86_ESP] == old_sp;
    const uint32_t exception_code = cpu->exception_code;
    last_handler_diagnostic.return_eip = cpu->eip;
    last_handler_diagnostic.return_esp = cpu->gpr[STRONGHOLD_X86_ESP];
    last_handler_diagnostic.return_eax = result;
    last_handler_diagnostic.exception_code = exception_code;
    last_handler_diagnostic.returned_to_sentinel =
        returned_to_sentinel ? 1u : 0u;
    last_handler_diagnostic.stack_balanced =
        stack_balanced ? 1u : 0u;
    last_handler_diagnostic.disposition = result;

    *cpu = saved_cpu;
    if (exception_code != 0u) {
        cpu->exception_code = exception_code;
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_DISPATCH_FAILED;
    }
    if (!returned_to_sentinel || !stack_balanced) {
        last_handler_diagnostic.dispatch_status =
            STRONGHOLD_WIN32_SEH_HANDLER_CALL_BAD_RETURN;
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_BAD_RETURN;
    }

    last_handler_diagnostic.dispatch_status =
        STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK;
    *disposition = result;
    return STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK;
}

/*
 * For the locked MSVC EH3 handler at 0x0053F3E0, _SEH_prolog4 installs
 * FS:[0] = EBP-0x10. The handler reads its EH3 scope pointer and try level
 * at EstablisherFrame+8 and +12, respectively, so EstablisherFrame is the
 * registration-record address itself, not the compiler EBP (record+0x10).
 * Until another handler's prologue proves a different layout, preserve the
 * registration address for every handler. Reject null records fail-closed.
 */
bool stronghold_win32_seh_resolve_establisher_frame(
    uint32_t handler_guest_va,
    uint32_t registration_guest_va,
    uint32_t *establisher_frame_guest_va)
{
    (void)handler_guest_va;
    if (establisher_frame_guest_va == NULL || registration_guest_va == 0u)
        return false;
    *establisher_frame_guest_va = registration_guest_va;
    return true;
}

StrongholdWin32SehSearchResult
stronghold_win32_seh_dispatch_search(
    StrongholdX86CpuState *cpu,
    uint32_t exception_record_guest_va,
    uint32_t context_guest_va,
    uint32_t dispatcher_context_guest_va,
    StrongholdWin32SehSearchSummary *summary)
{
    StrongholdWin32SehRegistrationRecord chain[
        STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES];
    StrongholdWin32SehSearchSummary candidate = { 0 };
    size_t frame_count = 0u;

    if (cpu == NULL || cpu->memory == NULL || summary == NULL ||
        exception_record_guest_va == 0u || context_guest_va == 0u ||
        dispatcher_context_guest_va == 0u ||
        (dispatcher_context_guest_va & 3u) != 0u)
        return STRONGHOLD_WIN32_SEH_SEARCH_INVALID;
    if (!stronghold_guest_memory_contains(
            cpu->memory, dispatcher_context_guest_va,
            STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES))
        return STRONGHOLD_WIN32_SEH_SEARCH_INVALID;

    const StrongholdWin32SehWalkResult walk =
        stronghold_win32_seh_walk_registration_chain(
            cpu, chain,
            STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES,
            &frame_count);
    if (walk != STRONGHOLD_WIN32_SEH_WALK_OK)
        return STRONGHOLD_WIN32_SEH_SEARCH_CHAIN_FAILED;

    candidate.disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;

    for (size_t i = 0u; i < frame_count; ++i) {
        uint32_t disposition = UINT32_MAX;
        uint32_t establisher_frame_guest_va = 0u;
        if (!stronghold_win32_seh_resolve_establisher_frame(
                chain[i].handler_guest_va, chain[i].guest_va,
                &establisher_frame_guest_va))
            return STRONGHOLD_WIN32_SEH_SEARCH_CHAIN_FAILED;

        const StrongholdWin32SehHandlerCallResult call_result =
            stronghold_win32_seh_invoke_guest_handler(
                cpu, chain[i].handler_guest_va,
                exception_record_guest_va, establisher_frame_guest_va,
                context_guest_va, dispatcher_context_guest_va,
                &disposition);
        if (call_result != STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK)
            return STRONGHOLD_WIN32_SEH_SEARCH_HANDLER_FAILED;

        ++candidate.frames_examined;
        if (disposition ==
            STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH)
            continue;
        if (disposition ==
            STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_EXECUTION) {
            candidate.disposition = disposition;
            candidate.handler_guest_va = chain[i].handler_guest_va;
            candidate.registration_guest_va = chain[i].guest_va;
            *summary = candidate;
            return STRONGHOLD_WIN32_SEH_SEARCH_OK;
        }
        if (disposition ==
                STRONGHOLD_WIN32_SEH_DISPOSITION_NESTED_EXCEPTION ||
            disposition ==
                STRONGHOLD_WIN32_SEH_DISPOSITION_COLLIDED_UNWIND)
            return STRONGHOLD_WIN32_SEH_SEARCH_UNSUPPORTED_DISPOSITION;
        return STRONGHOLD_WIN32_SEH_SEARCH_BAD_DISPOSITION;
    }

    *summary = candidate;
    return STRONGHOLD_WIN32_SEH_SEARCH_OK;
}

bool stronghold_win32_seh_restore_guest_context(
    StrongholdX86CpuState *cpu,
    uint32_t context_guest_va)
{
    uint32_t flags = 0u;
    uint32_t gs = 0u, fs = 0u, es = 0u, ds = 0u;
    uint32_t edi = 0u, esi = 0u, ebx = 0u, edx = 0u;
    uint32_t ecx = 0u, eax = 0u, ebp = 0u, eip = 0u;
    uint32_t cs = 0u, eflags = 0u, esp = 0u, ss = 0u;
    uint32_t stack_base = 0u, stack_limit = 0u;

    if (cpu == NULL || cpu->memory == NULL ||
        (context_guest_va & 3u) != 0u ||
        !stronghold_guest_memory_contains(
            cpu->memory, context_guest_va,
            STRONGHOLD_WIN32_X86_CONTEXT_BYTES))
        return false;

#define READ_CONTEXT_FIELD(member, offset)     do {         if (!read_u32(cpu->memory, context_guest_va + (offset), &(member)))             return false;     } while (0)

    READ_CONTEXT_FIELD(flags, STRONGHOLD_WIN32_X86_CONTEXT_FLAGS_OFFSET);
    if (flags != STRONGHOLD_WIN32_X86_CONTEXT_GUEST_FLAGS)
        return false;
    READ_CONTEXT_FIELD(gs, STRONGHOLD_WIN32_X86_CONTEXT_SEG_GS_OFFSET);
    READ_CONTEXT_FIELD(fs, STRONGHOLD_WIN32_X86_CONTEXT_SEG_FS_OFFSET);
    READ_CONTEXT_FIELD(es, STRONGHOLD_WIN32_X86_CONTEXT_SEG_ES_OFFSET);
    READ_CONTEXT_FIELD(ds, STRONGHOLD_WIN32_X86_CONTEXT_SEG_DS_OFFSET);
    READ_CONTEXT_FIELD(edi, STRONGHOLD_WIN32_X86_CONTEXT_EDI_OFFSET);
    READ_CONTEXT_FIELD(esi, STRONGHOLD_WIN32_X86_CONTEXT_ESI_OFFSET);
    READ_CONTEXT_FIELD(ebx, STRONGHOLD_WIN32_X86_CONTEXT_EBX_OFFSET);
    READ_CONTEXT_FIELD(edx, STRONGHOLD_WIN32_X86_CONTEXT_EDX_OFFSET);
    READ_CONTEXT_FIELD(ecx, STRONGHOLD_WIN32_X86_CONTEXT_ECX_OFFSET);
    READ_CONTEXT_FIELD(eax, STRONGHOLD_WIN32_X86_CONTEXT_EAX_OFFSET);
    READ_CONTEXT_FIELD(ebp, STRONGHOLD_WIN32_X86_CONTEXT_EBP_OFFSET);
    READ_CONTEXT_FIELD(eip, STRONGHOLD_WIN32_X86_CONTEXT_EIP_OFFSET);
    READ_CONTEXT_FIELD(cs, STRONGHOLD_WIN32_X86_CONTEXT_SEG_CS_OFFSET);
    READ_CONTEXT_FIELD(eflags, STRONGHOLD_WIN32_X86_CONTEXT_EFLAGS_OFFSET);
    READ_CONTEXT_FIELD(esp, STRONGHOLD_WIN32_X86_CONTEXT_ESP_OFFSET);
    READ_CONTEXT_FIELD(ss, STRONGHOLD_WIN32_X86_CONTEXT_SEG_SS_OFFSET);
#undef READ_CONTEXT_FIELD

    if (cpu->fs_base == 0u ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET, &stack_base) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET, &stack_limit) ||
        stack_limit == 0u || stack_base <= stack_limit ||
        esp < stack_limit || esp > stack_base ||
        !stronghold_guest_memory_contains(cpu->memory, eip, 1u))
        return false;

    cpu->gpr[STRONGHOLD_X86_EAX] = eax;
    cpu->gpr[STRONGHOLD_X86_ECX] = ecx;
    cpu->gpr[STRONGHOLD_X86_EDX] = edx;
    cpu->gpr[STRONGHOLD_X86_EBX] = ebx;
    cpu->gpr[STRONGHOLD_X86_ESP] = esp;
    cpu->gpr[STRONGHOLD_X86_EBP] = ebp;
    cpu->gpr[STRONGHOLD_X86_ESI] = esi;
    cpu->gpr[STRONGHOLD_X86_EDI] = edi;
    cpu->eip = eip;
    cpu->segment[0] = (uint16_t)cs;
    cpu->segment[1] = (uint16_t)ds;
    cpu->segment[2] = (uint16_t)es;
    cpu->segment[3] = (uint16_t)fs;
    cpu->segment[4] = (uint16_t)gs;
    cpu->segment[5] = (uint16_t)ss;
    stronghold_x86_eflags_unpack(cpu, eflags);
    return true;
}

StrongholdWin32SehHandlerCallResult
stronghold_win32_seh_invoke_guest_stdcall1(
    StrongholdX86CpuState *cpu,
    uint32_t callback_guest_va,
    uint32_t argument_guest_va,
    uint32_t *return_value)
{
    uint32_t stack_base = 0u;
    uint32_t stack_limit = 0u;
    uint32_t old_sp = 0u;
    uint32_t call_sp = 0u;
    uint32_t result = 0u;
    const uint32_t return_sentinel =
        STRONGHOLD_WIN32_SEH_HANDLER_RETURN_SENTINEL;
    StrongholdX86CpuState saved_cpu;

    if (cpu == NULL || cpu->memory == NULL || cpu->dispatch == NULL ||
        callback_guest_va == 0u || argument_guest_va == 0u ||
        return_value == NULL || cpu->exception_code != 0u)
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_INVALID;
    if (!stronghold_guest_memory_contains(cpu->memory, callback_guest_va, 1u) ||
        !stronghold_guest_memory_contains(cpu->memory, argument_guest_va, 4u))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_MEMORY;
    if (cpu->fs_base == 0u ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET, &stack_base) ||
        !stronghold_x86_fs_read32(
            cpu, STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET, &stack_limit))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_STACK_BOUNDS;

    old_sp = cpu->gpr[STRONGHOLD_X86_ESP];
    if (stack_limit == 0u || stack_base <= stack_limit ||
        old_sp < stack_limit || old_sp > stack_base ||
        old_sp - stack_limit < 2u * sizeof(uint32_t))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_STACK_BOUNDS;
    call_sp = old_sp - 2u * sizeof(uint32_t);
    if (call_sp < stack_limit ||
        !stronghold_guest_memory_contains(
            cpu->memory, call_sp, 2u * sizeof(uint32_t)))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_STACK_BOUNDS;

    if (!stronghold_guest_write32(cpu->memory, call_sp, return_sentinel) ||
        !stronghold_guest_write32(cpu->memory, call_sp + 4u, argument_guest_va))
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_MEMORY;

    saved_cpu = *cpu;
    cpu->gpr[STRONGHOLD_X86_ESP] = call_sp;
    if (!stronghold_recomp_dispatch_call(cpu, callback_guest_va)) {
        const uint32_t exception_code = cpu->exception_code;
        *cpu = saved_cpu;
        if (exception_code != 0u)
            cpu->exception_code = exception_code;
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_DISPATCH_FAILED;
    }

    result = cpu->gpr[STRONGHOLD_X86_EAX];
    const bool returned_to_sentinel = cpu->eip == return_sentinel;
    /* A WINAPI single-DWORD callback must return with RET 4. */
    const bool stack_balanced =
        cpu->gpr[STRONGHOLD_X86_ESP] == old_sp;
    const uint32_t exception_code = cpu->exception_code;
    *cpu = saved_cpu;
    if (exception_code != 0u) {
        cpu->exception_code = exception_code;
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_DISPATCH_FAILED;
    }
    if (!returned_to_sentinel || !stack_balanced)
        return STRONGHOLD_WIN32_SEH_HANDLER_CALL_BAD_RETURN;

    *return_value = result;
    return STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK;
}

