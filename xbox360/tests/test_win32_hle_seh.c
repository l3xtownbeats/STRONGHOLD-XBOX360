#include "win32_hle.h"
#include "guest_heap.h"
#include "win32_seh.h"

#include "guest_memory.h"
#include "recomp_call.h"
#include "recomp_dispatch.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    GUEST_BASE = 0x00400000u,
    GUEST_BYTES = 0x00300000u,
    TIB_VA = 0x005F0000u,
    STACK_LIMIT = 0x005E0000u,
    STACK_BASE = 0x005F0000u,
    ORIGINAL_ESP = 0x005EFF00u,
    FRAME_ONE = 0x005E8000u,
    HANDLER_ONE = 0x0054E904u,
    HANDLER_TWO = 0x0054E2D0u,
    HANDLER_EH3 = 0x0053F3E0u,
    EH3_COOKIE_GLOBAL = 0x0063E8C0u,
    EH3_SCOPE_POINTER = 0x005E9000u,
    FILTER_HANDLER = 0x00400810u,
    PROCESS_HEAP_BASE = 0x00500000u,
    SEH_SCRATCH_BASE = 0x005D0000u,
    SEH_SCRATCH_BYTES = 0x00010000u,
    PROCESS_HEAP_BYTES = 0x00010000u,
    PROCESS_HEAP_HANDLE = 0xE1000001u,
    RAISE_RETURN = 0x00537037u,
    RAISE_CALL = 0x00537031u,
    UNWIND_RETURN = 0x005371FAu,
    UNWIND_CALL = 0x005371F5u,
    UNWIND_THUNK = 0x0054E296u,
    STATUS_UNWIND = 0xC0000027u,
    EXCEPTION_UNWINDING = 0x00000002u,
    EXCEPTION_EXIT_UNWIND = 0x00000004u,
    RAISE_CODE = 0xE06D7363u,
    RECORD_VA = 0x005E1000u
};

typedef struct {
    uint8_t *arena;
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    StrongholdRecompEntry dispatch_storage[4];
    StrongholdRecompDispatch dispatch;
    StrongholdGuestHeap process_heap;
    StrongholdGuestHeapBlock heap_blocks[16];
} TestRuntime;

static uint32_t expected_exception_code;
static uint32_t expected_exception_flags;
static uint32_t requested_disposition;
static bool write_context_eax;
static uint32_t requested_filter_result;
static uint32_t unhandled_filter_calls;

static void test_frame_handler(StrongholdX86CpuState *cpu)
{
    uint32_t record_va = 0u;
    uint32_t frame_va = 0u;
    uint32_t context_va = 0u;
    uint32_t dispatcher_va = 0u;
    uint32_t exception_code = 0u;
    uint32_t exception_flags = 0u;
    uint32_t frame_compatibility_slot = 0u;

    assert(cpu != NULL && cpu->memory != NULL);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 4u, &record_va));
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 8u, &frame_va));
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 12u, &context_va));
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 16u, &dispatcher_va));
    assert(stronghold_guest_read32(
        cpu->memory, cpu->esp + 20u, &frame_compatibility_slot));
    assert(frame_va == FRAME_ONE);
    assert(dispatcher_va ==
        context_va + STRONGHOLD_WIN32_X86_CONTEXT_BYTES);
    assert(stronghold_guest_memory_contains(
        cpu->memory, dispatcher_va,
        STRONGHOLD_WIN32_SEH_DISPATCHER_CONTEXT_BYTES));
    assert(frame_compatibility_slot == FRAME_ONE);
    assert(stronghold_guest_read32(cpu->memory, record_va, &exception_code));
    assert(stronghold_guest_read32(cpu->memory, record_va + 4u, &exception_flags));
    assert(exception_code == expected_exception_code);
    assert((exception_flags & expected_exception_flags) == expected_exception_flags);

    if (write_context_eax) {
        assert(stronghold_guest_write32(
            cpu->memory,
            context_va + STRONGHOLD_WIN32_X86_CONTEXT_EAX_OFFSET,
            0x12345678u));
    }

    cpu->gpr[STRONGHOLD_X86_EAX] = requested_disposition;
    assert(stronghold_x86_ret32(cpu, cpu->memory, 0u));
}

static void test_unhandled_exception_filter(StrongholdX86CpuState *cpu)
{
    uint32_t pointers_va = 0u;
    uint32_t record_va = 0u;
    uint32_t context_va = 0u;
    uint32_t exception_code = 0u;
    uint32_t exception_flags = 0u;
    uint32_t context_flags = 0u;

    assert(cpu != NULL && cpu->memory != NULL);
    assert(stronghold_guest_read32(cpu->memory, cpu->esp + 4u, &pointers_va));
    assert(stronghold_guest_memory_contains(cpu->memory, pointers_va, 8u));
    assert(stronghold_guest_read32(cpu->memory, pointers_va, &record_va));
    assert(stronghold_guest_read32(cpu->memory, pointers_va + 4u, &context_va));
    assert(record_va >= SEH_SCRATCH_BASE);
    assert((uint64_t)record_va + STRONGHOLD_WIN32_EXCEPTION_RECORD_BYTES <=
        (uint64_t)SEH_SCRATCH_BASE + SEH_SCRATCH_BYTES);
    assert(context_va >= SEH_SCRATCH_BASE);
    assert((uint64_t)context_va + STRONGHOLD_WIN32_X86_CONTEXT_BYTES <= record_va);
    assert(stronghold_guest_read32(cpu->memory, record_va, &exception_code));
    assert(stronghold_guest_read32(cpu->memory, record_va + 4u, &exception_flags));
    assert(stronghold_guest_read32(
        cpu->memory, context_va + STRONGHOLD_WIN32_X86_CONTEXT_FLAGS_OFFSET,
        &context_flags));
    assert(exception_code == expected_exception_code);
    assert((exception_flags & expected_exception_flags) == expected_exception_flags);
    assert(context_flags == STRONGHOLD_WIN32_X86_CONTEXT_GUEST_FLAGS);

    ++unhandled_filter_calls;
    cpu->gpr[STRONGHOLD_X86_EAX] = requested_filter_result;
    assert(stronghold_x86_ret32(cpu, cpu->memory, 4u));
}

static bool runtime_init(TestRuntime *test)
{
    memset(test, 0, sizeof(*test));
    test->arena = (uint8_t *)calloc(1u, GUEST_BYTES);
    if (test->arena == NULL)
        return false;
    if (!stronghold_guest_memory_init(
            &test->memory, test->arena, GUEST_BASE, GUEST_BYTES) ||
        !stronghold_guest_heap_init(
            &test->process_heap, &test->memory, PROCESS_HEAP_BASE,
            PROCESS_HEAP_BYTES, test->heap_blocks,
            sizeof(test->heap_blocks) / sizeof(test->heap_blocks[0])) ||
        !stronghold_win32_hle_context_init(&test->context, &test->memory) ||
        !stronghold_win32_hle_attach_process_heap(
            &test->context, &test->process_heap, PROCESS_HEAP_HANDLE) ||
        !stronghold_recomp_dispatch_init(
            &test->dispatch, test->dispatch_storage, 4u) ||
        stronghold_recomp_bind(
            &test->dispatch, HANDLER_ONE, test_frame_handler) !=
            STRONGHOLD_RECOMP_DISPATCH_OK ||
        stronghold_recomp_bind(
            &test->dispatch, HANDLER_TWO, test_frame_handler) !=
            STRONGHOLD_RECOMP_DISPATCH_OK ||
        stronghold_recomp_bind(
            &test->dispatch, HANDLER_EH3, test_frame_handler) !=
            STRONGHOLD_RECOMP_DISPATCH_OK ||
        stronghold_recomp_bind(
            &test->dispatch, FILTER_HANDLER,
            test_unhandled_exception_filter) !=
            STRONGHOLD_RECOMP_DISPATCH_OK)
        return false;

    stronghold_x86_cpu_reset(&test->cpu);
    if (!stronghold_x86_cpu_bind_runtime(
            &test->cpu, &test->memory, &test->dispatch))
        return false;
    test->cpu.host_context = &test->context;
    test->cpu.fs_base = TIB_VA;
    test->cpu.esp = ORIGINAL_ESP;
    test->cpu.seh_scratch_base = SEH_SCRATCH_BASE;
    test->cpu.seh_scratch_size = SEH_SCRATCH_BYTES;
    test->cpu.seh_scratch_top = SEH_SCRATCH_BASE + SEH_SCRATCH_BYTES;
    test->cpu.eip = UNWIND_THUNK;
    test->cpu.gpr[STRONGHOLD_X86_EAX] = 0xAAAAAAAAu;
    test->context.dispatch = &test->dispatch;

    if (!stronghold_guest_write32(
            &test->memory,
            TIB_VA + STRONGHOLD_WIN32_SEH_TIB_STACK_BASE_OFFSET,
            STACK_BASE) ||
        !stronghold_guest_write32(
            &test->memory,
            TIB_VA + STRONGHOLD_WIN32_SEH_TIB_STACK_LIMIT_OFFSET,
            STACK_LIMIT) ||
        !stronghold_guest_write32(
            &test->memory, FRAME_ONE + 4u, HANDLER_ONE) ||
        !stronghold_guest_write32(
            &test->memory, FRAME_ONE,
            STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END) ||
        !stronghold_x86_fs_write32(&test->cpu, 0u, FRAME_ONE))
        return false;
    return true;
}

static void runtime_destroy(TestRuntime *test)
{
    if (test == NULL)
        return;
    free(test->arena);
    test->arena = NULL;
}

static void write_raise_call(TestRuntime *test, uint32_t flags)
{
    static const uint8_t call_bytes[6] = {
        0xFFu, 0x15u, 0x1Cu, 0x21u, 0x55u, 0x00u
    };
    assert(stronghold_guest_write_bytes(
        &test->memory, RAISE_CALL, call_bytes, sizeof(call_bytes)));
    assert(stronghold_guest_write32(
        &test->memory, ORIGINAL_ESP, RAISE_RETURN));
    assert(stronghold_guest_write32(
        &test->memory, ORIGINAL_ESP + 4u, RAISE_CODE));
    assert(stronghold_guest_write32(
        &test->memory, ORIGINAL_ESP + 8u, flags));
    assert(stronghold_guest_write32(
        &test->memory, ORIGINAL_ESP + 12u, 0u));
    assert(stronghold_guest_write32(
        &test->memory, ORIGINAL_ESP + 16u, 0u));
    test->cpu.esp = ORIGINAL_ESP;
    test->cpu.eip = UNWIND_THUNK;
    test->cpu.exception_code = 0u;
}

static void test_eh3_cookie_scope_pointer_diagnostic(void)
{
    TestRuntime test;
    uint32_t disposition = UINT32_MAX;
    uint32_t diagnostic_value = 0u;
    const uint32_t context_va = RECORD_VA + 0x100u;
    const uint32_t dispatcher_context_va =
        context_va + STRONGHOLD_WIN32_X86_CONTEXT_BYTES;
    const uint32_t cookie = UINT32_C(0xA5C35A7E);
    const uint32_t scope_value = UINT32_C(0x13579BDF);

    assert(runtime_init(&test));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = EXCEPTION_UNWINDING;
    requested_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    write_context_eax = false;
    assert(stronghold_guest_write32(
        &test.memory, RECORD_VA, expected_exception_code));
    assert(stronghold_guest_write32(
        &test.memory, RECORD_VA + 4u, expected_exception_flags));
    assert(stronghold_guest_write32(
        &test.memory, EH3_COOKIE_GLOBAL, cookie));
    assert(stronghold_guest_write32(
        &test.memory, FRAME_ONE + 8u, EH3_SCOPE_POINTER ^ cookie));
    assert(stronghold_guest_write32(
        &test.memory, EH3_SCOPE_POINTER, scope_value));

    assert(stronghold_win32_seh_invoke_guest_handler(
        &test.cpu, HANDLER_EH3, RECORD_VA, FRAME_ONE, context_va,
        dispatcher_context_va, &disposition) ==
        STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);
    StrongholdWin32SehHandlerDiagnostic diagnostic = { 0 };
    assert(stronghold_win32_seh_get_last_handler_diagnostic(&diagnostic));
    assert(diagnostic.handler_guest_va == HANDLER_EH3);
    assert(diagnostic.frame_cookie_guest_va ==
        (EH3_SCOPE_POINTER ^ cookie));
    assert(diagnostic.eh3_cookie_global_readable == 1u);
    assert(diagnostic.eh3_cookie_global_value == cookie);
    assert(diagnostic.eh3_decoded_scope_pointer == EH3_SCOPE_POINTER);
    assert(diagnostic.eh3_scope_pointer_mapped == 1u);
    assert(diagnostic.eh3_scope_pointer_readable == 1u);
    assert(diagnostic.eh3_scope_pointer_value == scope_value);

    /* A decoded but unmapped pointer is reported, never dereferenced. */
    const uint32_t unmapped_pointer = UINT32_C(0x7FFFFFF0);
    assert(stronghold_guest_write32(
        &test.memory, FRAME_ONE + 8u, unmapped_pointer ^ cookie));
    disposition = UINT32_MAX;
    assert(stronghold_win32_seh_invoke_guest_handler(
        &test.cpu, HANDLER_EH3, RECORD_VA, FRAME_ONE, context_va,
        dispatcher_context_va, &disposition) ==
        STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);
    memset(&diagnostic, 0, sizeof(diagnostic));
    assert(stronghold_win32_seh_get_last_handler_diagnostic(&diagnostic));
    assert(diagnostic.eh3_decoded_scope_pointer == unmapped_pointer);
    assert(diagnostic.eh3_scope_pointer_mapped == 0u);
    assert(diagnostic.eh3_scope_pointer_readable == 0u);
    assert(diagnostic.eh3_scope_pointer_value == 0u);
    assert(stronghold_guest_read32(
        &test.memory, EH3_SCOPE_POINTER, &diagnostic_value));
    assert(diagnostic_value == scope_value);

    runtime_destroy(&test);
}

static void test_seh_handler_establisher_frame_bounds(void)
{
    TestRuntime test;
    uint32_t disposition = UINT32_MAX;
    const uint32_t context_va = RECORD_VA + 0x100u;
    const uint32_t dispatcher_context_va =
        context_va + STRONGHOLD_WIN32_X86_CONTEXT_BYTES;

    assert(runtime_init(&test));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = EXCEPTION_UNWINDING;
    requested_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    write_context_eax = false;
    assert(stronghold_guest_write32(
        &test.memory, RECORD_VA, expected_exception_code));
    assert(stronghold_guest_write32(
        &test.memory, RECORD_VA + 4u, expected_exception_flags));

    /* Largest negative probe in the locked PE is -0x4EC (0x54E904). */
    assert(stronghold_win32_seh_invoke_guest_handler(
        &test.cpu, HANDLER_ONE, RECORD_VA, FRAME_ONE, context_va,
        dispatcher_context_va, &disposition) == STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);
    assert(disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH);

    /* A second verified wrapper reads through EstablisherFrame+0x0C. */
    disposition = UINT32_MAX;
    assert(stronghold_win32_seh_invoke_guest_handler(
        &test.cpu, HANDLER_TWO, RECORD_VA, FRAME_ONE, context_va,
        dispatcher_context_va, &disposition) == STRONGHOLD_WIN32_SEH_HANDLER_CALL_OK);
    assert(disposition ==
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH);

    /* An otherwise mapped frame whose -0x4EC cookie is below StackLimit
     * must be rejected before the guest handler is dispatched. */
    assert(stronghold_win32_seh_invoke_guest_handler(
        &test.cpu, HANDLER_ONE, RECORD_VA,
        STACK_LIMIT + 0x100u, context_va, dispatcher_context_va, &disposition) ==
        STRONGHOLD_WIN32_SEH_HANDLER_CALL_STACK_BOUNDS);

    /* The positive +0x0C read may not cross StackBase. */
    assert(stronghold_win32_seh_invoke_guest_handler(
        &test.cpu, HANDLER_TWO, RECORD_VA,
        STACK_BASE - 0x0Cu, context_va, dispatcher_context_va, &disposition) ==
        STRONGHOLD_WIN32_SEH_HANDLER_CALL_STACK_BOUNDS);

    /* Unknown handler entrypoints are never treated as generic C callbacks. */
    assert(stronghold_win32_seh_invoke_guest_handler(
        &test.cpu, HANDLER_TWO + 1u, RECORD_VA, FRAME_ONE,
        context_va, dispatcher_context_va, &disposition) ==
        STRONGHOLD_WIN32_SEH_HANDLER_CALL_UNSUPPORTED_HANDLER);

    runtime_destroy(&test);
}

static void test_raise_exception_continue_execution(void)
{
    TestRuntime test;
    assert(runtime_init(&test));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = 0u;
    requested_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_EXECUTION;
    write_context_eax = true;
    write_raise_call(&test, 0u);

    stronghold_win32_hle_raise_exception(&test.cpu);

    assert(!test.context.process_exit_requested);
    assert(test.cpu.exception_code == 0u);
    assert(test.cpu.eip == RAISE_RETURN);
    assert(test.cpu.esp == ORIGINAL_ESP + 20u);
    assert(test.cpu.gpr[STRONGHOLD_X86_EAX] == 0x12345678u);
    uint32_t registration_next = 0u;
    uint32_t registration_handler = 0u;
    assert(stronghold_guest_read32(
        &test.memory, FRAME_ONE, &registration_next));
    assert(stronghold_guest_read32(
        &test.memory, FRAME_ONE + 4u, &registration_handler));
    assert(registration_next == STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END);
    assert(registration_handler == HANDLER_ONE);
    assert(test.cpu.seh_scratch_top ==
        SEH_SCRATCH_BASE + SEH_SCRATCH_BYTES);
    runtime_destroy(&test);
}

static void assert_process_heap_released(const TestRuntime *test)
{
    assert(test->process_heap.block_count == 1u);
    assert(test->process_heap.blocks[0].free);
    assert(test->process_heap.blocks[0].guest_base == PROCESS_HEAP_BASE);
    assert(test->process_heap.blocks[0].size == PROCESS_HEAP_BYTES);
}

static void test_raise_exception_unhandled_filter(void)
{
    TestRuntime test;
    assert(runtime_init(&test));
    test.context.unhandled_exception_filter_guest_va = FILTER_HANDLER;
    assert(stronghold_x86_fs_write32(
        &test.cpu, 0u, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = 0u;
    unhandled_filter_calls = 0u;
    requested_filter_result = UINT32_C(0xFFFFFFFF);
    write_context_eax = false;
    write_raise_call(&test, 0u);
    stronghold_win32_hle_raise_exception(&test.cpu);
    assert(unhandled_filter_calls == 1u);
    /* The callback's exact pointer pair is recorded by the guest filter; the
     * restored CPU must resume at the verified RaiseException return site. */
    assert(!test.context.process_exit_requested);
    assert(test.cpu.exception_code == 0u);
    assert(test.cpu.eip == RAISE_RETURN);
    assert(test.cpu.esp == ORIGINAL_ESP + 20u);
    assert_process_heap_released(&test);
    runtime_destroy(&test);

    unhandled_filter_calls = 0u;
    assert(runtime_init(&test));
    test.context.unhandled_exception_filter_guest_va = FILTER_HANDLER;
    assert(stronghold_x86_fs_write32(
        &test.cpu, 0u, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = 0u;
    requested_filter_result = 0u;
    write_raise_call(&test, 0u);
    stronghold_win32_hle_raise_exception(&test.cpu);
    assert(unhandled_filter_calls == 1u);
    assert(test.context.process_exit_requested);
    assert(test.context.process_exit_code == RAISE_CODE);
    assert(test.cpu.exception_code == STRONGHOLD_WIN32_STATUS_PROCESS_EXIT);
    assert_process_heap_released(&test);
    runtime_destroy(&test);

    unhandled_filter_calls = 0u;
    assert(runtime_init(&test));
    test.context.unhandled_exception_filter_guest_va = FILTER_HANDLER;
    assert(stronghold_x86_fs_write32(
        &test.cpu, 0u, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = 1u;
    requested_filter_result = UINT32_C(0xFFFFFFFF);
    write_raise_call(&test, 1u);
    stronghold_win32_hle_raise_exception(&test.cpu);
    assert(unhandled_filter_calls == 1u);
    assert(test.context.process_exit_requested);
    assert(test.context.process_exit_code == 0xC0000025u);
    assert(test.cpu.exception_code == STRONGHOLD_WIN32_STATUS_PROCESS_EXIT);
    assert_process_heap_released(&test);
    runtime_destroy(&test);

    /* EXCEPTION_EXECUTE_HANDLER cannot resume an already-unhandled top-level
     * frame; the runtime exits rather than fabricating an outer handler. */
    unhandled_filter_calls = 0u;
    assert(runtime_init(&test));
    test.context.unhandled_exception_filter_guest_va = FILTER_HANDLER;
    assert(stronghold_x86_fs_write32(
        &test.cpu, 0u, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = 0u;
    requested_filter_result = 1u;
    write_raise_call(&test, 0u);
    stronghold_win32_hle_raise_exception(&test.cpu);
    assert(unhandled_filter_calls == 1u);
    assert(test.context.process_exit_requested);
    assert(test.context.process_exit_code == RAISE_CODE);
    assert(test.cpu.exception_code == STRONGHOLD_WIN32_STATUS_PROCESS_EXIT);
    assert_process_heap_released(&test);
    runtime_destroy(&test);

    /* Invalid LONG return values fail closed and still free EXCEPTION_POINTERS. */
    unhandled_filter_calls = 0u;
    assert(runtime_init(&test));
    test.context.unhandled_exception_filter_guest_va = FILTER_HANDLER;
    assert(stronghold_x86_fs_write32(
        &test.cpu, 0u, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = 0u;
    requested_filter_result = 2u;
    write_raise_call(&test, 0u);
    stronghold_win32_hle_raise_exception(&test.cpu);
    assert(unhandled_filter_calls == 1u);
    assert(test.context.process_exit_requested);
    assert(test.context.process_exit_code == 0xC0000026u);
    assert(test.cpu.exception_code == STRONGHOLD_WIN32_STATUS_PROCESS_EXIT);
    assert_process_heap_released(&test);
    runtime_destroy(&test);
}

static void test_raise_exception_unhandled_and_noncontinuable(void)
{
    TestRuntime test;
    assert(runtime_init(&test));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = 0u;
    requested_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    write_context_eax = false;
    assert(stronghold_x86_fs_write32(
        &test.cpu, 0u, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    write_raise_call(&test, 0u);
    stronghold_win32_hle_raise_exception(&test.cpu);
    assert(test.context.process_exit_requested);
    assert(test.context.process_exit_code == RAISE_CODE);
    assert(test.cpu.exception_code == STRONGHOLD_WIN32_STATUS_PROCESS_EXIT);
    runtime_destroy(&test);

    assert(runtime_init(&test));
    expected_exception_code = RAISE_CODE;
    expected_exception_flags = 1u;
    requested_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_EXECUTION;
    write_raise_call(&test, 1u);
    stronghold_win32_hle_raise_exception(&test.cpu);
    assert(test.context.process_exit_requested);
    assert(test.context.process_exit_code == 0xC0000025u);
    assert(test.cpu.exception_code == STRONGHOLD_WIN32_STATUS_PROCESS_EXIT);
    runtime_destroy(&test);
}

static void test_rtl_unwind_exception_record_rollback(void)
{
    TestRuntime test;
    static const uint8_t thunk_bytes[6] = {
        0xFFu, 0x25u, 0x14u, 0x21u, 0x55u, 0x00u
    };
    const uint32_t displacement = UNWIND_THUNK - UNWIND_RETURN;
    const uint8_t call_bytes[5] = {
        0xE8u, (uint8_t)(displacement & 0xFFu),
        (uint8_t)((displacement >> 8) & 0xFFu),
        (uint8_t)((displacement >> 16) & 0xFFu),
        (uint8_t)((displacement >> 24) & 0xFFu)
    };
    uint32_t flags = 0u;
    uint32_t chain_head = 0u;

    assert(runtime_init(&test));
    assert(stronghold_guest_write_bytes(
        &test.memory, UNWIND_CALL, call_bytes, sizeof(call_bytes)));
    assert(stronghold_guest_write_bytes(
        &test.memory, UNWIND_THUNK, thunk_bytes, sizeof(thunk_bytes)));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP, UNWIND_RETURN));
    assert(stronghold_guest_write32(&test.memory, ORIGINAL_ESP + 4u, 0u));
    assert(stronghold_guest_write32(&test.memory, ORIGINAL_ESP + 8u, 0u));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP + 12u, RECORD_VA));
    assert(stronghold_guest_write32(&test.memory, ORIGINAL_ESP + 16u, 0x1234u));
    assert(stronghold_guest_write32(&test.memory, RECORD_VA, RAISE_CODE));
    assert(stronghold_guest_write32(&test.memory, RECORD_VA + 4u, 0x10u));

    expected_exception_code = RAISE_CODE;
    expected_exception_flags = EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND;
    requested_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_NESTED_EXCEPTION;
    write_context_eax = false;
    test.cpu.esp = ORIGINAL_ESP;
    test.cpu.eip = UNWIND_THUNK;
    test.cpu.exception_code = 0u;

    stronghold_win32_hle_rtl_unwind(&test.cpu);

    assert(test.context.process_exit_requested);
    assert(test.cpu.exception_code == STRONGHOLD_WIN32_STATUS_PROCESS_EXIT);
    assert(stronghold_guest_read32(
        &test.memory, RECORD_VA + 4u, &flags));
    assert(flags == 0x10u);
    assert(stronghold_guest_read32(&test.memory, TIB_VA, &chain_head));
    assert(chain_head == FRAME_ONE);
    runtime_destroy(&test);
}

static void test_rtl_unwind_target_frame(void)
{
    TestRuntime test;
    static const uint8_t thunk_bytes[6] = {
        0xFFu, 0x25u, 0x14u, 0x21u, 0x55u, 0x00u
    };
    const uint32_t target_frame = FRAME_ONE + 0x10u;
    const uint32_t return_value = 0xAABBCCDDu;
    const uint32_t displacement = UNWIND_THUNK - UNWIND_RETURN;
    const uint8_t call_bytes[5] = {
        0xE8u,
        (uint8_t)(displacement & 0xFFu),
        (uint8_t)((displacement >> 8) & 0xFFu),
        (uint8_t)((displacement >> 16) & 0xFFu),
        (uint8_t)((displacement >> 24) & 0xFFu)
    };
    uint32_t exception_head = 0u;

    assert(runtime_init(&test));
    assert(stronghold_guest_write_bytes(
        &test.memory, UNWIND_CALL, call_bytes, sizeof(call_bytes)));
    assert(stronghold_guest_write_bytes(
        &test.memory, UNWIND_THUNK, thunk_bytes, sizeof(thunk_bytes)));

    /* The top frame is unwound; TargetFrame remains registered and is not
     * itself invoked as a cleanup handler. */
    assert(stronghold_guest_write32(
        &test.memory, FRAME_ONE, target_frame));
    assert(stronghold_guest_write32(
        &test.memory, FRAME_ONE + 4u, HANDLER_ONE));
    assert(stronghold_guest_write32(
        &test.memory, target_frame,
        STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    assert(stronghold_guest_write32(
        &test.memory, target_frame + 4u, HANDLER_ONE));

    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP, UNWIND_RETURN));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP + 4u, target_frame));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP + 8u, UNWIND_RETURN));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP + 12u, 0u));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP + 16u, return_value));

    expected_exception_code = STATUS_UNWIND;
    expected_exception_flags = EXCEPTION_UNWINDING;
    requested_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    write_context_eax = false;
    test.cpu.esp = ORIGINAL_ESP;
    test.cpu.eip = UNWIND_THUNK;
    test.cpu.exception_code = 0u;

    stronghold_win32_hle_rtl_unwind(&test.cpu);

    assert(!test.context.process_exit_requested);
    assert(test.cpu.exception_code == 0u);
    assert(test.cpu.eip == UNWIND_RETURN);
    assert(test.cpu.esp == target_frame);
    assert(test.cpu.gpr[STRONGHOLD_X86_EAX] == return_value);
    assert(stronghold_guest_read32(
        &test.memory, TIB_VA, &exception_head));
    assert(exception_head == target_frame);
    runtime_destroy(&test);
}

static void test_rtl_unwind_exit(void)
{
    TestRuntime test;
    static const uint8_t thunk_bytes[6] = {
        0xFFu, 0x25u, 0x14u, 0x21u, 0x55u, 0x00u
    };
    uint8_t call_bytes[5] = { 0xE8u, 0u, 0u, 0u, 0u };
    const uint32_t displacement = UNWIND_THUNK - UNWIND_RETURN;

    assert(runtime_init(&test));
    call_bytes[1] = (uint8_t)(displacement & 0xFFu);
    call_bytes[2] = (uint8_t)((displacement >> 8) & 0xFFu);
    call_bytes[3] = (uint8_t)((displacement >> 16) & 0xFFu);
    call_bytes[4] = (uint8_t)((displacement >> 24) & 0xFFu);
    assert(stronghold_guest_write_bytes(
        &test.memory, UNWIND_CALL, call_bytes, sizeof(call_bytes)));
    assert(stronghold_guest_write_bytes(
        &test.memory, UNWIND_THUNK, thunk_bytes, sizeof(thunk_bytes)));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP, UNWIND_RETURN));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP + 4u, 0u));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP + 8u, 0u));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP + 12u, 0u));
    assert(stronghold_guest_write32(
        &test.memory, ORIGINAL_ESP + 16u, 0x55AAu));

    expected_exception_code = STATUS_UNWIND;
    expected_exception_flags = EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND;
    requested_disposition =
        STRONGHOLD_WIN32_SEH_DISPOSITION_CONTINUE_SEARCH;
    write_context_eax = false;
    test.cpu.esp = ORIGINAL_ESP;
    test.cpu.eip = UNWIND_THUNK;
    test.cpu.exception_code = 0u;

    stronghold_win32_hle_rtl_unwind(&test.cpu);

    uint32_t exception_head = 0u;
    assert(stronghold_guest_read32(
        &test.memory, TIB_VA, &exception_head));
    assert(exception_head == STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END);
    assert(test.context.process_exit_requested);
    assert(test.context.process_exit_code == 0x55AAu);
    assert(test.cpu.exception_code == STRONGHOLD_WIN32_STATUS_PROCESS_EXIT);
    runtime_destroy(&test);
}

int main(void)
{
    test_eh3_cookie_scope_pointer_diagnostic();
    test_seh_handler_establisher_frame_bounds();
    test_raise_exception_continue_execution();
    test_raise_exception_unhandled_filter();
    test_raise_exception_unhandled_and_noncontinuable();
    test_rtl_unwind_target_frame();
    test_rtl_unwind_exit();
    test_rtl_unwind_exception_record_rollback();
    puts("win32_hle_seh: PASS");
    return 0;
}
