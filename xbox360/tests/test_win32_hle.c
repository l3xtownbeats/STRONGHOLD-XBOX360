#include "win32_hle.h"
#include "win32_imports.h"
#include "recomp_dispatch.h"
#include "guest_module_registry.h"
#include "guest_heap.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    bool exists;
    bool fail_create;
    uint32_t create_calls;
} TestPathState;

static bool test_path_exists(void *user, const char *path, bool directory)
{
    TestPathState *const state = (TestPathState *)user;
    return state != NULL && directory && state->exists &&
        strcmp(path, "Game:\\userdata") == 0;
}

static bool test_create_directory(
    void *user, const char *path, uint32_t *last_error)
{
    TestPathState *const state = (TestPathState *)user;
    assert(state != NULL);
    assert(last_error != NULL);
    assert(strcmp(path, "Game:\\userdata") == 0);
    ++state->create_calls;
    if (state->fail_create) {
        *last_error = 5u; /* ERROR_ACCESS_DENIED */
        return false;
    }
    state->exists = true;
    *last_error = 0u;
    return true;
}


static void invoke_wide_char_to_multi_byte(
    StrongholdGuestMemory *memory,
    StrongholdX86CpuState *cpu,
    uint32_t stack,
    uint32_t return_address,
    uint32_t code_page,
    uint32_t flags,
    uint32_t source,
    uint32_t source_count,
    uint32_t destination,
    uint32_t destination_capacity,
    uint32_t default_char,
    uint32_t used_default)
{
    cpu->gpr[STRONGHOLD_X86_ESP] = stack;
    assert(stronghold_guest_write32(memory, stack, return_address));
    assert(stronghold_guest_write32(memory, stack + 4u, code_page));
    assert(stronghold_guest_write32(memory, stack + 8u, flags));
    assert(stronghold_guest_write32(memory, stack + 12u, source));
    assert(stronghold_guest_write32(memory, stack + 16u, source_count));
    assert(stronghold_guest_write32(memory, stack + 20u, destination));
    assert(stronghold_guest_write32(memory, stack + 24u, destination_capacity));
    assert(stronghold_guest_write32(memory, stack + 28u, default_char));
    assert(stronghold_guest_write32(memory, stack + 32u, used_default));
    stronghold_win32_hle_wide_char_to_multi_byte(cpu);
}


static void prepare_stdcall(
    StrongholdGuestMemory *memory,
    StrongholdX86CpuState *cpu,
    uint32_t stack,
    uint32_t return_address,
    const uint32_t *arguments,
    size_t argument_count)
{
    assert(memory != NULL && cpu != NULL && arguments != NULL);
    cpu->gpr[STRONGHOLD_X86_ESP] = stack;
    assert(stronghold_guest_write32(memory, stack, return_address));
    for (size_t i = 0u; i < argument_count; ++i)
        assert(stronghold_guest_write32(
            memory, stack + 4u + (uint32_t)(i * 4u), arguments[i]));
}

int main(void)
{
    uint8_t arena[0x5000] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    StrongholdWin32ImportBinding import_storage[2];
    StrongholdWin32ImportTable import_table;
    StrongholdRecompEntry dispatch_storage[2];
    StrongholdRecompDispatch dispatch;
    StrongholdPe32Import imported_symbol = { 0 };
    uint32_t stub_va = 0u;

    assert(stronghold_guest_memory_init(&memory, arena, 0x00400000u,
                                        sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    assert(stronghold_win32_import_table_init(&import_table, import_storage, 2u));
    assert(stronghold_recomp_dispatch_init(&dispatch, dispatch_storage, 2u));
    assert(stronghold_win32_import_bind_name(
        &import_table, "KERNEL32.dll", "GetLastError", 0x00400040u) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_win32_import_bind_name(
        &import_table, "KERNEL32.dll", "SetLastError", 0x00400044u) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_recomp_bind(&dispatch, 0x00400040u,
                                  stronghold_win32_hle_get_last_error) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(&dispatch, 0x00400044u,
                                  stronghold_win32_hle_set_last_error) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    stronghold_x86_cpu_reset(&cpu);
    cpu.host_context = &context;
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    cpu.eip = 0x00401000u;
    context.last_error = 0x00000005u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00402000u));
    strcpy(imported_symbol.module, "kernel32.DLL");
    strcpy(imported_symbol.name, "GetLastError");
    assert(stronghold_win32_import_resolve(&import_table, &imported_symbol,
                                           &stub_va));
    assert(stub_va == 0x00400040u);
    cpu.eip = stub_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 5u);
    assert(cpu.eip == 0x00402000u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x00400024u);

    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00403000u));
    assert(stronghold_guest_write32(&memory, 0x00400024u, 0xDEADBEEFu));
    strcpy(imported_symbol.name, "SetLastError");
    assert(stronghold_win32_import_resolve(&import_table, &imported_symbol,
                                           &stub_va));
    assert(stub_va == 0x00400044u);
    assert(stronghold_recomp_invoke(&dispatch, stub_va, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eip == 0x00403000u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x00400028u);
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00404000u));
    cpu.eip = 0x00400040u;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0xDEADBEEFu);
    assert(cpu.eip == 0x00404000u);

    /* TLS diagnostics must expose allocation, valid/invalid GetValue, and
     * per-thread SetValue state using the same stdcall ABI as guest imports. */
    {
        const uint32_t tls_stack = 0x00400020u;
        uint32_t tls_args[2] = {0u, 0x12345678u};
        cpu.host_context = &context;
        cpu.memory = &memory;
        cpu.thread_id = 1u;
        cpu.gpr[STRONGHOLD_X86_ESP] = tls_stack;
        assert(stronghold_guest_write32(
            &memory, tls_stack, 0x00406000u));
        stronghold_win32_hle_tls_alloc(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(context.tls_diagnostics.alloc_calls == 1u);
        assert(context.tls_diagnostics.alloc_last_result == 0u);

        prepare_stdcall(&memory, &cpu, tls_stack, 0x00406004u,
                        tls_args, 1u);
        stronghold_win32_hle_tls_get_value(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(context.tls_diagnostics.get_calls == 1u);
        assert(context.tls_diagnostics.get_last_index == 0u);
        assert(context.tls_diagnostics.get_last_valid == 1u);
        assert(context.tls_diagnostics.get_last_error == 0u);

        prepare_stdcall(&memory, &cpu, tls_stack, 0x00406008u,
                        tls_args, 2u);
        stronghold_win32_hle_tls_set_value(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(context.tls_diagnostics.set_calls == 1u);
        assert(context.tls_diagnostics.set_last_index == 0u);
        assert(context.tls_diagnostics.set_last_value == 0x12345678u);
        assert(context.tls_diagnostics.set_last_result == 1u);

        tls_args[0] = 0u;
        prepare_stdcall(&memory, &cpu, tls_stack, 0x0040600Cu,
                        tls_args, 1u);
        stronghold_win32_hle_tls_get_value(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x12345678u);
        assert(context.tls_diagnostics.get_calls == 2u);
        assert(context.tls_diagnostics.get_last_value == 0x12345678u);

        tls_args[0] = STRONGHOLD_WIN32_HLE_TLS_SLOTS;
        prepare_stdcall(&memory, &cpu, tls_stack, 0x00406010u,
                        tls_args, 1u);
        stronghold_win32_hle_tls_get_value(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(context.tls_diagnostics.get_last_valid == 0u);
        assert(context.tls_diagnostics.get_last_error == 87u);
    }

    /* Kernel32 FLS APIs must be independently callable through the same
     * per-logical-thread storage while retaining the guest cleanup callback. */
    {
        const uint32_t fls_stack = 0x00400020u;
        const uint32_t callback = 0x0053F03Bu;
        uint32_t fls_args[2] = {callback, 0u};

        prepare_stdcall(&memory, &cpu, fls_stack, 0x00406014u,
                        fls_args, 1u);
        stronghold_win32_hle_fls_alloc(&cpu);
        assert(cpu.exception_code == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == fls_stack + 8u);
        assert(context.fls_diagnostics.alloc_calls == 1u);
        assert(context.fls_diagnostics.alloc_last_callback == callback);
        assert(context.fls_diagnostics.alloc_last_result == 0u);
        assert(context.fls_callbacks[0] == callback);
        assert(context.tls_used[0]);
        assert(context.fls_used[0]);

        fls_args[0] = 0u;
        fls_args[1] = 0x02001060u;
        prepare_stdcall(&memory, &cpu, fls_stack, 0x00406018u,
                        fls_args, 2u);
        stronghold_win32_hle_fls_set_value(&cpu);
        assert(cpu.exception_code == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(context.fls_diagnostics.set_calls == 1u);
        assert(context.tls_threads[0].fls_values[0] == 0x02001060u);
        assert(context.tls_threads[0].values[0] == 0x12345678u);

        fls_args[0] = 0u;
        prepare_stdcall(&memory, &cpu, fls_stack, 0x0040601Cu,
                        fls_args, 1u);
        stronghold_win32_hle_fls_get_value(&cpu);
        assert(cpu.exception_code == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x02001060u);
        assert(context.fls_diagnostics.get_calls == 1u);

        prepare_stdcall(&memory, &cpu, fls_stack, 0x00406020u,
                        fls_args, 1u);
        stronghold_win32_hle_fls_free(&cpu);
        assert(cpu.exception_code == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(context.fls_diagnostics.free_calls == 1u);
        assert(context.fls_diagnostics.free_last_index == 0u);
        assert(context.fls_diagnostics.free_last_result == 1u);
        assert(context.tls_used[0]);
        assert(!context.fls_used[0]);
        assert(context.fls_callbacks[0] == 0u);
    }

    /* CRT's dynamic DecodePointer bootstrap requires a reversible guest
     * pointer transform with exact stdcall argument/return stack behavior. */
    {
        const uint32_t pointer_stack = 0x00400020u;
        const uint32_t pointer_values[] = {
            0x0053EE75u, /* Stronghold's TlsAlloc-backed FlsAlloc thunk */
            0xF0000050u, /* synthetic KERNEL32!TlsAlloc import stub */
            0x0063FDF8u, /* guest GetProcAddress cache cell */
            0u
        };

        for (size_t i = 0u;
             i < sizeof(pointer_values) / sizeof(pointer_values[0]); ++i) {
            uint32_t pointer_args[1] = {pointer_values[i]};
            prepare_stdcall(&memory, &cpu, pointer_stack, 0x00406100u,
                            pointer_args, 1u);
            stronghold_win32_hle_encode_pointer(&cpu);
            assert(cpu.exception_code == 0u);
            assert(cpu.gpr[STRONGHOLD_X86_EAX] == pointer_values[i]);
            assert(cpu.eip == 0x00406100u);
            assert(cpu.gpr[STRONGHOLD_X86_ESP] == pointer_stack + 8u);
            const uint32_t encoded_pointer = cpu.gpr[STRONGHOLD_X86_EAX];

            prepare_stdcall(&memory, &cpu, pointer_stack, 0x00406104u,
                            &encoded_pointer, 1u);
            stronghold_win32_hle_decode_pointer(&cpu);
            assert(cpu.exception_code == 0u);
            assert(cpu.gpr[STRONGHOLD_X86_EAX] == pointer_values[i]);
            assert(cpu.eip == 0x00406104u);
            assert(cpu.gpr[STRONGHOLD_X86_ESP] == pointer_stack + 8u);
        }
    }

    /* TerminateProcess is supported for GetCurrentProcess's pseudo-handle
     * only; foreign process handles fail without setting the process exit flag. */
    cpu.memory = &memory;
    cpu.host_context = &context;
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    cpu.exception_code = 0u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405000u));
    assert(stronghold_guest_write32(&memory, 0x00400024u, UINT32_MAX));
    assert(stronghold_guest_write32(&memory, 0x00400028u, 0x13572468u));
    stronghold_win32_hle_terminate_process(&cpu);
    assert(context.process_exit_requested);
    assert(context.process_exit_code == 0x13572468u);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_PROCESS_EXIT);
    assert(cpu.eip == 0x00405000u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x0040002Cu);

    context.process_exit_requested = false;
    context.process_exit_code = 0u;
    cpu.exception_code = 0u;
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405100u));
    assert(stronghold_guest_write32(&memory, 0x00400024u, 0x12345678u));
    assert(stronghold_guest_write32(&memory, 0x00400028u, 0x89ABCDEFu));
    stronghold_win32_hle_terminate_process(&cpu);
    assert(!context.process_exit_requested);
    assert(context.process_exit_code == 0u);
    assert(cpu.exception_code == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.eip == 0x00405100u);

    /* A rejected foreign process handle must expose ERROR_INVALID_HANDLE. */
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405200u));
    cpu.eip = 0x00400040u;
    stronghold_win32_hle_get_last_error(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 6u);
    assert(cpu.eip == 0x00405200u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x00400024u);

    /* Built-in modules use stable opaque handles and resident base references.
     * External audio/video DLLs remain unavailable until their real adapters exist. */
    assert(context.builtin_module_refcounts[0] == 1u);
    memcpy(arena + 0x30u, "kernel32", sizeof("kernel32"));
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405300u));
    assert(stronghold_guest_write32(&memory, 0x00400024u, 0x00400030u));
    stronghold_win32_hle_get_module_handle_a(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == STRONGHOLD_WIN32_HLE_MODULE_KERNEL32);
    assert(context.builtin_module_refcounts[0] == 1u);

    memcpy(arena + 0x30u, "KERNEL32.DLL", sizeof("KERNEL32.DLL"));
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405310u));
    assert(stronghold_guest_write32(&memory, 0x00400024u, 0x00400030u));
    stronghold_win32_hle_load_library_a(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == STRONGHOLD_WIN32_HLE_MODULE_KERNEL32);
    assert(context.builtin_module_refcounts[0] == 2u);
    assert(cpu.exception_code == 0u);

    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405320u));
    assert(stronghold_guest_write32(
        &memory, 0x00400024u, STRONGHOLD_WIN32_HLE_MODULE_KERNEL32));
    stronghold_win32_hle_free_library(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(context.builtin_module_refcounts[0] == 1u);

    /* A GetModuleHandle result has no releasable LoadLibrary reference. */
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405330u));
    assert(stronghold_guest_write32(
        &memory, 0x00400024u, STRONGHOLD_WIN32_HLE_MODULE_KERNEL32));
    stronghold_win32_hle_free_library(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405331u));
    stronghold_win32_hle_get_last_error(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 6u);

    memcpy(arena + 0x30u, "mss32.dll", sizeof("mss32.dll"));
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405340u));
    assert(stronghold_guest_write32(&memory, 0x00400024u, 0x00400030u));
    stronghold_win32_hle_load_library_a(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405341u));
    stronghold_win32_hle_get_last_error(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 126u);

    /* GetModuleFileNameA resolves resident HMODULEs to their modeled
     * Windows system paths; these are guest names, not Xbox physical files. */
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405370u));
    assert(stronghold_guest_write32(
        &memory, 0x00400024u, STRONGHOLD_WIN32_HLE_MODULE_KERNEL32));
    assert(stronghold_guest_write32(&memory, 0x00400028u, 0x00400100u));
    assert(stronghold_guest_write32(&memory, 0x0040002Cu, 96u));
    stronghold_win32_hle_get_module_file_name_a(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] ==
           (uint32_t)strlen("C:\\Windows\\System32\\kernel32.dll"));
    assert(strcmp((const char *)arena + 0x100u,
                  "C:\\Windows\\System32\\kernel32.dll") == 0);
    assert(cpu.exception_code == 0u);
    assert(cpu.eip == 0x00405370u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x00400030u);

    /* Short buffers remain bounded, null-terminated and report error 122. */
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405371u));
    assert(stronghold_guest_write32(
        &memory, 0x00400024u, STRONGHOLD_WIN32_HLE_MODULE_KERNEL32));
    assert(stronghold_guest_write32(&memory, 0x00400028u, 0x00400180u));
    assert(stronghold_guest_write32(&memory, 0x0040002Cu, 8u));
    stronghold_win32_hle_get_module_file_name_a(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 8u);
    assert(strcmp((const char *)arena + 0x180u, "C:\\Wind") == 0);
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405372u));
    stronghold_win32_hle_get_last_error(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 122u);

    memcpy(arena + 0x30u, "game:\\kernel32.dll", sizeof("game:\\kernel32.dll"));
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405350u));
    assert(stronghold_guest_write32(&memory, 0x00400024u, 0x00400030u));
    stronghold_win32_hle_load_library_a(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    context.builtin_module_refcounts[0] = UINT32_MAX;
    memcpy(arena + 0x30u, "kernel32.dll", sizeof("kernel32.dll"));
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405360u));
    assert(stronghold_guest_write32(&memory, 0x00400024u, 0x00400030u));
    stronghold_win32_hle_load_library_a(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00405361u));
    stronghold_win32_hle_get_last_error(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 8u);
    context.builtin_module_refcounts[0] = 1u;

    cpu.host_context = NULL;
    cpu.exception_code = 0u;
    stronghold_win32_hle_get_last_error(&cpu);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);

    assert(!stronghold_win32_hle_context_init(NULL, &memory));
    assert(!stronghold_win32_hle_context_init(&context, NULL));

    /* CP_UTF8 path used by Stronghold's delayed MultiByteToWideChar import. */
    {
        const uint32_t sp=0x00400020u,src=0x00400080u,dst=0x004000A0u;
        const uint8_t utf8[]={0x41u,0xD0u,0x9Fu};
        assert(stronghold_guest_write_bytes(&memory,src,utf8,sizeof(utf8)));
        stronghold_x86_cpu_reset(&cpu);cpu.host_context=&context;cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405380u));
        assert(stronghold_guest_write32(&memory,sp+4u,65001u));
        assert(stronghold_guest_write32(&memory,sp+8u,0u));
        assert(stronghold_guest_write32(&memory,sp+12u,src));
        assert(stronghold_guest_write32(&memory,sp+16u,3u));
        assert(stronghold_guest_write32(&memory,sp+20u,dst));
        assert(stronghold_guest_write32(&memory,sp+24u,2u));
        stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==2u&&cpu.gpr[STRONGHOLD_X86_ESP]==sp+28u);
        uint16_t w=0u;
        assert(stronghold_guest_read16(&memory,dst,&w)&&w==0x41u);
        assert(stronghold_guest_read16(&memory,dst+2u,&w)&&w==0x041Fu);
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405381u));
        assert(stronghold_guest_write32(&memory,sp+4u,65001u));
        assert(stronghold_guest_write32(&memory,sp+8u,0u));
        assert(stronghold_guest_write32(&memory,sp+12u,src));
        assert(stronghold_guest_write32(&memory,sp+16u,3u));
        assert(stronghold_guest_write32(&memory,sp+20u,0u));
        assert(stronghold_guest_write32(&memory,sp+24u,0u));
        stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==2u);
        const uint8_t bad[]={0xC0u,0xAFu};
        assert(stronghold_guest_write_bytes(&memory,src,bad,sizeof(bad)));
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405382u));
        assert(stronghold_guest_write32(&memory,sp+4u,65001u));
        assert(stronghold_guest_write32(&memory,sp+8u,8u));
        assert(stronghold_guest_write32(&memory,sp+12u,src));
        assert(stronghold_guest_write32(&memory,sp+16u,2u));
        assert(stronghold_guest_write32(&memory,sp+20u,dst));
        assert(stronghold_guest_write32(&memory,sp+24u,2u));
        stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405383u));
        stronghold_win32_hle_get_last_error(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==1113u);
        assert(stronghold_guest_write_bytes(&memory,src,utf8,sizeof(utf8)));
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405384u));
        assert(stronghold_guest_write32(&memory,sp+4u,65001u));
        assert(stronghold_guest_write32(&memory,sp+8u,0u));
        assert(stronghold_guest_write32(&memory,sp+12u,src));
        assert(stronghold_guest_write32(&memory,sp+16u,3u));
        assert(stronghold_guest_write32(&memory,sp+20u,dst));
        assert(stronghold_guest_write32(&memory,sp+24u,1u));
        stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405385u));
        stronghold_win32_hle_get_last_error(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==122u);

        /* Windows-1251 Cyrillic must decode to the expected UTF-16 code units. */
        {
            const uint8_t cp1251[]={0xCFu,0xF0u,0xE8u,0xE2u,0xE5u,0xF2u};
            const uint16_t expected[]={0x041Fu,0x0440u,0x0438u,0x0432u,0x0435u,0x0442u};
            assert(stronghold_guest_write_bytes(&memory,src,cp1251,sizeof(cp1251)));
            cpu.gpr[STRONGHOLD_X86_ESP]=sp;
            assert(stronghold_guest_write32(&memory,sp,0x00405386u));
            assert(stronghold_guest_write32(&memory,sp+4u,1251u));
            assert(stronghold_guest_write32(&memory,sp+8u,8u));
            assert(stronghold_guest_write32(&memory,sp+12u,src));
            assert(stronghold_guest_write32(&memory,sp+16u,(uint32_t)sizeof(cp1251)));
            assert(stronghold_guest_write32(&memory,sp+20u,dst));
            assert(stronghold_guest_write32(&memory,sp+24u,6u));
            stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
            assert(cpu.gpr[STRONGHOLD_X86_EAX]==6u);
            for(uint32_t i=0u;i<6u;++i){
                uint16_t actual=0u;
                assert(stronghold_guest_read16(&memory,dst+i*2u,&actual));
                assert(actual==expected[i]);
            }

            /* The sizing query returns the required UTF-16 code-unit count. */
            cpu.gpr[STRONGHOLD_X86_ESP]=sp;
            assert(stronghold_guest_write32(&memory,sp,0x00405387u));
            assert(stronghold_guest_write32(&memory,sp+4u,1251u));
            assert(stronghold_guest_write32(&memory,sp+8u,0u));
            assert(stronghold_guest_write32(&memory,sp+12u,src));
            assert(stronghold_guest_write32(&memory,sp+16u,(uint32_t)sizeof(cp1251)));
            assert(stronghold_guest_write32(&memory,sp+20u,0u));
            assert(stronghold_guest_write32(&memory,sp+24u,0u));
            stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
            assert(cpu.gpr[STRONGHOLD_X86_EAX]==6u);

            /* Undefined CP1251 byte 0x98 becomes U+FFFD unless strict mode is set. */
            {
                const uint8_t undefined_byte[]={0x98u};
                uint16_t actual=0u;
                assert(stronghold_guest_write_bytes(&memory,src,undefined_byte,sizeof(undefined_byte)));
                cpu.gpr[STRONGHOLD_X86_ESP]=sp;
                assert(stronghold_guest_write32(&memory,sp,0x00405388u));
                assert(stronghold_guest_write32(&memory,sp+4u,1251u));
                assert(stronghold_guest_write32(&memory,sp+8u,0u));
                assert(stronghold_guest_write32(&memory,sp+12u,src));
                assert(stronghold_guest_write32(&memory,sp+16u,1u));
                assert(stronghold_guest_write32(&memory,sp+20u,dst));
                assert(stronghold_guest_write32(&memory,sp+24u,1u));
                stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
                assert(cpu.gpr[STRONGHOLD_X86_EAX]==1u);
                assert(stronghold_guest_read16(&memory,dst,&actual)&&actual==0xFFFDu);

                cpu.gpr[STRONGHOLD_X86_ESP]=sp;
                assert(stronghold_guest_write32(&memory,sp,0x00405389u));
                assert(stronghold_guest_write32(&memory,sp+4u,1251u));
                assert(stronghold_guest_write32(&memory,sp+8u,8u));
                assert(stronghold_guest_write32(&memory,sp+12u,src));
                assert(stronghold_guest_write32(&memory,sp+16u,1u));
                assert(stronghold_guest_write32(&memory,sp+20u,dst));
                assert(stronghold_guest_write32(&memory,sp+24u,1u));
                stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
                cpu.gpr[STRONGHOLD_X86_ESP]=sp;
                assert(stronghold_guest_write32(&memory,sp,0x0040538Au));
                stronghold_win32_hle_get_last_error(&cpu);
                assert(cpu.gpr[STRONGHOLD_X86_EAX]==1113u);
            }
            /* Unsupported conversion flags fail with ERROR_INVALID_FLAGS. */
            cpu.gpr[STRONGHOLD_X86_ESP]=sp;
            assert(stronghold_guest_write32(&memory,sp,0x0040538Bu));
            assert(stronghold_guest_write32(&memory,sp+4u,1251u));
            assert(stronghold_guest_write32(&memory,sp+8u,1u));
            assert(stronghold_guest_write32(&memory,sp+12u,src));
            assert(stronghold_guest_write32(&memory,sp+16u,1u));
            assert(stronghold_guest_write32(&memory,sp+20u,dst));
            assert(stronghold_guest_write32(&memory,sp+24u,1u));
            stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
            cpu.gpr[STRONGHOLD_X86_ESP]=sp;
            assert(stronghold_guest_write32(&memory,sp,0x0040538Cu));
            stronghold_win32_hle_get_last_error(&cpu);
            assert(cpu.gpr[STRONGHOLD_X86_EAX]==1004u);
        }
    }


    /* GetProcAddress resolves mapped guest PE exports by module base,
     * exact symbol name or low-word ordinal; forwarders fail closed. */
    {
        const uint32_t module_base = 0x00401000u;
        const uint32_t sp = 0x00400020u;
        const uint32_t name_va = 0x00400080u;
        StrongholdPe32Image image = { 0 };
        StrongholdGuestModule module_storage[1] = { 0 };
        StrongholdGuestModuleRegistry registry = { 0 };
        const char module_name[] = "fixture.dll";
        const char export_name[] = "FixtureExport";

        image.machine = STRONGHOLD_PE32_MACHINE_I386;
        image.image_base = module_base;
        image.size_of_image = 0x1000u;
        image.export_directory_rva = 0x200u;
        image.export_directory_size = 0x100u;
        image.section_count = 1u;
        image.sections[0].virtual_address = 0u;
        image.sections[0].mapped_size = 0x1000u;
        image.sections[0].virtual_size = 0x1000u;

        assert(stronghold_guest_write32(&memory,module_base+0x20Cu,0x320u));
        assert(stronghold_guest_write32(&memory,module_base+0x210u,5u));
        assert(stronghold_guest_write32(&memory,module_base+0x214u,1u));
        assert(stronghold_guest_write32(&memory,module_base+0x218u,1u));
        assert(stronghold_guest_write32(&memory,module_base+0x21Cu,0x300u));
        assert(stronghold_guest_write32(&memory,module_base+0x220u,0x304u));
        assert(stronghold_guest_write32(&memory,module_base+0x224u,0x308u));
        assert(stronghold_guest_write32(&memory,module_base+0x300u,0x500u));
        assert(stronghold_guest_write32(&memory,module_base+0x304u,0x310u));
        assert(stronghold_guest_write16(&memory,module_base+0x308u,0u));
        assert(stronghold_guest_write_bytes(&memory,module_base+0x310u,
                                            export_name,sizeof(export_name)));
        assert(stronghold_guest_write_bytes(&memory,module_base+0x320u,
                                            module_name,sizeof(module_name)));
        assert(stronghold_guest_module_registry_init(&registry,module_storage,1u));
        assert(stronghold_guest_module_register(&registry,module_name,&image)==
               STRONGHOLD_GUEST_MODULE_OK);
        context.module_registry=&registry;

        stronghold_x86_cpu_reset(&cpu);
        cpu.host_context=&context;
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405390u));
        assert(stronghold_guest_write32(&memory,sp+4u,module_base));
        assert(stronghold_guest_write_bytes(&memory,name_va,
                                            export_name,sizeof(export_name)));
        assert(stronghold_guest_write32(&memory,sp+8u,name_va));
        stronghold_win32_hle_get_proc_address(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==module_base+0x500u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP]==sp+12u);
        assert(cpu.eip==0x00405390u);

        /* Ordinal 5 resolves to the same entry and is passed as a pointer value. */
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405391u));
        assert(stronghold_guest_write32(&memory,sp+4u,module_base));
        assert(stronghold_guest_write32(&memory,sp+8u,5u));
        stronghold_win32_hle_get_proc_address(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==module_base+0x500u);

        /* Export names remain case-sensitive. */
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405392u));
        assert(stronghold_guest_write_bytes(&memory,name_va,"fixtureexport",14u));
        assert(stronghold_guest_write32(&memory,sp+4u,module_base));
        assert(stronghold_guest_write32(&memory,sp+8u,name_va));
        stronghold_win32_hle_get_proc_address(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==0u);
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405393u));
        stronghold_win32_hle_get_last_error(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==127u);

        /* Unknown module bases and forwarders never produce fake function VAs. */
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405394u));
        assert(stronghold_guest_write32(&memory,sp+4u,module_base+0x2000u));
        assert(stronghold_guest_write32(&memory,sp+8u,5u));
        stronghold_win32_hle_get_proc_address(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==0u);
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405395u));
        stronghold_win32_hle_get_last_error(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==6u);

        assert(stronghold_guest_write32(&memory,module_base+0x300u,0x240u));
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405396u));
        assert(stronghold_guest_write32(&memory,sp+4u,module_base));
        assert(stronghold_guest_write32(&memory,sp+8u,5u));
        stronghold_win32_hle_get_proc_address(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==0u);
        cpu.gpr[STRONGHOLD_X86_ESP]=sp;
        assert(stronghold_guest_write32(&memory,sp,0x00405397u));
        stronghold_win32_hle_get_last_error(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX]==127u);
        context.module_registry=NULL;
    }

    /* Offline-only networking is explicit failure, never fake success. */
    {
        const uint32_t sp = 0x00400020u;
        const uint32_t clsid_va = 0x00400100u;
        const uint32_t iid_va = 0x00400120u;
        const uint32_t output_va = 0x00400140u;
        const uint32_t scratch_va = 0x00400180u;
        static const uint8_t clsid_directplay[16] = {
            0x20u, 0x6Du, 0xEBu, 0xD1u, 0x23u, 0x89u, 0xD0u, 0x11u,
            0x9Du, 0x97u, 0x00u, 0xA0u, 0xC9u, 0x0Au, 0x43u, 0xCBu
        };
        static const uint8_t iid_directplay4a[16] = {
            0x31u, 0xC5u, 0xB1u, 0x0Au, 0x45u, 0x47u, 0xD1u, 0x11u,
            0xA7u, 0xA1u, 0x00u, 0x00u, 0xF8u, 0x03u, 0xABu, 0xFCu
        };
        uint32_t value = UINT32_MAX;

        assert(stronghold_guest_write_bytes(
            &memory, clsid_va, clsid_directplay, sizeof(clsid_directplay)));
        assert(stronghold_guest_write_bytes(
            &memory, iid_va, iid_directplay4a, sizeof(iid_directplay4a)));

        /* CoInitialize(NULL): S_OK first, S_FALSE on repeated initialization. */
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405400u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        stronghold_win32_hle_co_initialize(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.eip == 0x00405400u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 8u);
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405401u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        stronghold_win32_hle_co_initialize(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(cpu.eip == 0x00405401u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 8u);
        assert(context.com_init_count == 2u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405402u));
        stronghold_ole_hle_co_uninitialize(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.eip == 0x00405402u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 4u);
        assert(context.com_init_count == 1u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405403u));
        stronghold_ole_hle_co_uninitialize(&cpu);
        assert(context.com_init_count == 0u);
        assert(cpu.eip == 0x00405403u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 4u);

        /* DirectPlay COM activation is reported as class-not-registered and
         * always clears the caller's output-interface pointer. */
        assert(stronghold_guest_write32(&memory, output_va, UINT32_MAX));
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405410u));
        assert(stronghold_guest_write32(&memory, sp + 4u, clsid_va));
        assert(stronghold_guest_write32(&memory, sp + 8u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 12u, 1u));
        assert(stronghold_guest_write32(&memory, sp + 16u, iid_va));
        assert(stronghold_guest_write32(&memory, sp + 20u, output_va));
        stronghold_win32_hle_co_create_instance(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x80040154u);
        assert(cpu.eip == 0x00405410u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 24u);
        assert(stronghold_guest_read32(&memory, output_va, &value));
        assert(value == 0u);

        /* Winsock 1.1 is intentionally unavailable; caller skips host lookup. */
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405420u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0x0101u));
        assert(stronghold_guest_write32(&memory, sp + 8u, scratch_va));
        stronghold_win32_hle_wsa_startup(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 10091u);
        assert(cpu.eip == 0x00405420u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 12u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405430u));
        assert(stronghold_guest_write32(&memory, sp + 4u, scratch_va));
        assert(stronghold_guest_write32(&memory, sp + 8u, 0x50u));
        stronghold_win32_hle_gethostname(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
        assert(cpu.eip == 0x00405430u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 12u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405440u));
        assert(stronghold_guest_write32(&memory, sp + 4u, scratch_va));
        stronghold_win32_hle_gethostbyname(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.eip == 0x00405440u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 8u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405450u));
        stronghold_win32_hle_wsa_cleanup(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
        assert(cpu.eip == 0x00405450u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 4u);

        /* DirectPlayCreate reports DPERR_UNAVAILABLE and nulls the interface. */
        assert(stronghold_guest_write32(&memory, output_va, UINT32_MAX));
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405460u));
        assert(stronghold_guest_write32(&memory, sp + 4u, clsid_va));
        assert(stronghold_guest_write32(&memory, sp + 8u, output_va));
        assert(stronghold_guest_write32(&memory, sp + 12u, 0u));
        stronghold_win32_hle_direct_play_create(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x887700FAu);
        assert(cpu.eip == 0x00405460u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 16u);
        assert(stronghold_guest_read32(&memory, output_va, &value));
        assert(value == 0u);
    }


    /* Miles HLE deliberately selects the original PE32 no-audio branch. */
    {
        const uint32_t sp = 0x00400020u;
        const uint32_t driver_output_va = 0x00400140u;
        const uint32_t wave_output_va = 0x00400144u;
        const uint32_t format_va = 0x00400180u;
        uint32_t value = UINT32_MAX;

        assert(stronghold_guest_write32(&memory, driver_output_va, UINT32_MAX));
        assert(stronghold_guest_write32(&memory, wave_output_va, UINT32_MAX));
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405500u));
        assert(stronghold_guest_write32(&memory, sp + 4u, driver_output_va));
        assert(stronghold_guest_write32(&memory, sp + 8u, wave_output_va));
        assert(stronghold_guest_write32(&memory, sp + 12u, UINT32_MAX));
        assert(stronghold_guest_write32(&memory, sp + 16u, format_va));
        stronghold_mss32_hle_wave_out_open(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(cpu.eip == 0x00405500u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 20u);
        assert(stronghold_guest_read32(&memory, driver_output_va, &value));
        assert(value == 0u);
        assert(stronghold_guest_read32(&memory, wave_output_va, &value));
        assert(value == 0u);

        /* The remaining media-facing calls fail closed: no stream, no file,
         * no sample handle, and no fabricated buffer readiness. */
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405510u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 8u, format_va));
        assert(stronghold_guest_write32(&memory, sp + 12u, 0u));
        stronghold_mss32_hle_open_stream(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.eip == 0x00405510u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 16u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405520u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        stronghold_mss32_hle_stream_status(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
        assert(cpu.eip == 0x00405520u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 8u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405530u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        stronghold_mss32_hle_sample_buffer_ready(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.eip == 0x00405530u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 8u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405540u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 8u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 12u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 16u, 0u));
        stronghold_mss32_hle_load_sample_buffer(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_MAX);
        assert(cpu.eip == 0x00405540u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 20u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405550u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 8u, 0u));
        stronghold_mss32_hle_file_read(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.eip == 0x00405550u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 12u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405560u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        stronghold_mss32_hle_file_size(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.eip == 0x00405560u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 8u);

        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405570u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        stronghold_mss32_hle_sample_status(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.eip == 0x00405570u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 8u);
    }


    /* Bink is intentionally no-video. Every handle-producing open returns
     * NULL; the game's immediate BinkSetVolume call is safe on that NULL.
     * Frame APIs never claim to decode or copy a frame. */
    {
        const uint32_t sp = 0x00400020u;
#define RUN_BINK_NULL_HANDLE(handler, argument_bytes, expected_eax, return_va) \
        do { \
            cpu.gpr[STRONGHOLD_X86_ESP] = sp; \
            assert(stronghold_guest_write32(&memory, sp, (return_va))); \
            for (uint32_t off = 4u; off <= (uint32_t)(argument_bytes); off += 4u) \
                assert(stronghold_guest_write32(&memory, sp + off, 0u)); \
            handler(&cpu); \
            assert(cpu.gpr[STRONGHOLD_X86_EAX] == (expected_eax)); \
            assert(cpu.eip == (return_va)); \
            assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 4u + (uint32_t)(argument_bytes)); \
            assert(cpu.exception_code == 0u); \
        } while (0)

        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_open, 8u, 0u, 0x00405600u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_open_miles, 4u, 0u, 0x00405610u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_set_sound_system, 8u, 0u, 0x00405620u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_close, 4u, 0u, 0x00405630u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_set_volume, 12u, 0u, 0x00405640u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_do_frame, 4u, UINT32_MAX, 0x00405650u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_pause, 8u, UINT32_MAX, 0x00405660u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_dd_surface_type, 4u, 0u, 0x00405670u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_copy_to_buffer, 28u, UINT32_MAX, 0x00405680u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_next_frame, 4u, 0u, 0x00405690u);
        RUN_BINK_NULL_HANDLE(
            stronghold_bink_hle_wait, 4u, 1u, 0x004056A0u);
#undef RUN_BINK_NULL_HANDLE
    }


    /* Optional platform services fail closed without fake dialogs, registry
     * values, external process launch, or COM apartment teardown. */
    {
        const uint32_t sp = 0x00400020u;
        uint32_t value = UINT32_MAX;
#define RUN_OPTIONAL_HLE(handler, argument_bytes, expected_eax, return_va) \
        do { \
            cpu.gpr[STRONGHOLD_X86_ESP] = sp; \
            assert(stronghold_guest_write32(&memory, sp, (return_va))); \
            for (uint32_t off = 4u; off <= (uint32_t)(argument_bytes); off += 4u) \
                assert(stronghold_guest_write32(&memory, sp + off, 0u)); \
            handler(&cpu); \
            assert(cpu.gpr[STRONGHOLD_X86_EAX] == (expected_eax)); \
            assert(cpu.eip == (return_va)); \
            assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 4u + (uint32_t)(argument_bytes)); \
            assert(cpu.exception_code == 0u); \
        } while (0)

        RUN_OPTIONAL_HLE(
            stronghold_comdlg_hle_get_open_file_name_a, 4u, 0u, 0x00405700u);
        RUN_OPTIONAL_HLE(
            stronghold_comdlg_hle_get_save_file_name_a, 4u, 0u, 0x00405710u);

        assert(stronghold_guest_write32(&memory, 0x00400160u, UINT32_MAX));
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405720u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0x80000001u));
        assert(stronghold_guest_write32(&memory, sp + 8u, 0x00400180u));
        assert(stronghold_guest_write32(&memory, sp + 12u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 16u, 0x20019u));
        assert(stronghold_guest_write32(&memory, sp + 20u, 0x00400160u));
        stronghold_advapi_hle_reg_open_key_ex_a(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 2u); /* ERROR_FILE_NOT_FOUND */
        assert(cpu.eip == 0x00405720u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 24u);
        assert(stronghold_guest_read32(&memory, 0x00400160u, &value));
        assert(value == 0u);

        assert(stronghold_guest_write32(&memory, 0x00400160u, UINT32_MAX));
        assert(stronghold_guest_write32(&memory, 0x00400164u, UINT32_MAX));
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, 0x00405730u));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 8u, 0x00400180u));
        assert(stronghold_guest_write32(&memory, sp + 12u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 16u, 0x00400160u));
        assert(stronghold_guest_write32(&memory, sp + 20u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 24u, 0x00400164u));
        stronghold_advapi_hle_reg_query_value_ex_a(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 2u);
        assert(cpu.eip == 0x00405730u);
        assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 28u);
        assert(stronghold_guest_read32(&memory, 0x00400160u, &value));
        assert(value == 0u);
        assert(stronghold_guest_read32(&memory, 0x00400164u, &value));
        assert(value == 0u);

        RUN_OPTIONAL_HLE(
            stronghold_advapi_hle_reg_close_key, 4u, 6u, 0x00405740u);
        RUN_OPTIONAL_HLE(
            stronghold_shell_hle_execute_a, 24u, 2u, 0x00405750u);
        RUN_OPTIONAL_HLE(
            stronghold_ole_hle_co_uninitialize, 0u, 0u, 0x00405760u);

        /* SHGetFolderPathA maps the exact observed CSIDL_PERSONAL|CREATE
         * request to Game:\\userdata, following the title's HDD/USB mount. */
        {
            TestPathState path_state = {0};
            const uint32_t path_va = 0x00400180u;
            char returned_path[32] = {0};
            context.path_exists = test_path_exists;
            context.path_exists_user = &path_state;
            context.create_directory = test_create_directory;
            context.create_directory_user = &path_state;

            cpu.gpr[STRONGHOLD_X86_ESP] = sp;
            assert(stronghold_guest_write32(&memory, sp, 0x00405770u));
            assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
            assert(stronghold_guest_write32(&memory, sp + 8u, 0x8005u));
            assert(stronghold_guest_write32(&memory, sp + 12u, 0u));
            assert(stronghold_guest_write32(&memory, sp + 16u, 0u));
            assert(stronghold_guest_write32(&memory, sp + 20u, path_va));
            stronghold_shfolder_hle_get_path_a(&cpu);
            assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u); /* S_OK */
            assert(cpu.eip == 0x00405770u);
            assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 24u);
            assert(path_state.create_calls == 1u);
            assert(stronghold_guest_read_bytes(
                &memory, path_va, (uint8_t *)returned_path,
                sizeof(returned_path)));
            assert(strcmp(returned_path, "Game:\\userdata") == 0);

            /* Existing title-local data is reused; no second create occurs. */
            cpu.gpr[STRONGHOLD_X86_ESP] = sp;
            assert(stronghold_guest_write32(&memory, sp, 0x00405771u));
            assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
            assert(stronghold_guest_write32(&memory, sp + 8u, 0x8005u));
            assert(stronghold_guest_write32(&memory, sp + 12u, 0u));
            assert(stronghold_guest_write32(&memory, sp + 16u, 0u));
            assert(stronghold_guest_write32(&memory, sp + 20u, path_va));
            stronghold_shfolder_hle_get_path_a(&cpu);
            assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
            assert(path_state.create_calls == 1u);

            /* A read-only/unavailable Game: mount fails honestly. */
            path_state.exists = false;
            path_state.fail_create = true;
            memset(returned_path, 0x5A, sizeof(returned_path));
            assert(stronghold_guest_write_bytes(
                &memory, path_va, (const uint8_t *)returned_path,
                sizeof(returned_path)));
            cpu.gpr[STRONGHOLD_X86_ESP] = sp;
            assert(stronghold_guest_write32(&memory, sp, 0x00405772u));
            assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
            assert(stronghold_guest_write32(&memory, sp + 8u, 0x8005u));
            assert(stronghold_guest_write32(&memory, sp + 12u, 0u));
            assert(stronghold_guest_write32(&memory, sp + 16u, 0u));
            assert(stronghold_guest_write32(&memory, sp + 20u, path_va));
            stronghold_shfolder_hle_get_path_a(&cpu);
            assert(cpu.gpr[STRONGHOLD_X86_EAX] == UINT32_C(0x80070005));
            assert(cpu.eip == 0x00405772u);
            assert(cpu.gpr[STRONGHOLD_X86_ESP] == sp + 24u);
            context.path_exists = NULL;
            context.path_exists_user = NULL;
            context.create_directory = NULL;
            context.create_directory_user = NULL;
        }
#undef RUN_OPTIONAL_HLE
    }

    /* Dynamic code-page discovery for the original game's NLS bootstrap. */
    {
        const uint32_t sp = 0x00400020u;
        const uint32_t ret = 0x00405390u;
        const uint32_t info_va = 0x00400100u;
        const uint32_t src_va = info_va + 0x40u;
        const uint32_t dst_va = info_va + 0x60u;
        uint32_t max_char_size = 0u;
        uint8_t byte = 0u;
        uint16_t wide = 0u;

        stronghold_x86_cpu_reset(&cpu);
        cpu.host_context = &context;
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, ret));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u)); /* CP_ACP */
        assert(stronghold_guest_write32(&memory, sp + 8u, info_va));
        stronghold_win32_hle_get_cp_info(&cpu);
        assert(cpu.exception_code == 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(cpu.eip == ret && cpu.gpr[STRONGHOLD_X86_ESP] == sp + 12u);
        assert(stronghold_guest_read32(&memory, info_va, &max_char_size));
        assert(max_char_size == 1u);
        assert(stronghold_guest_read8(&memory, info_va + 4u, &byte) && byte == '?');
        assert(stronghold_guest_read8(&memory, info_va + 5u, &byte) && byte == 0u);
        for (uint32_t i = 6u; i < 20u; ++i) {
            assert(stronghold_guest_read8(&memory, info_va + i, &byte));
            assert(byte == 0u);
        }

        /* CP_UTF8 reports a four-byte maximum character size. */
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, ret));
        assert(stronghold_guest_write32(&memory, sp + 4u, 65001u));
        assert(stronghold_guest_write32(&memory, sp + 8u, info_va));
        stronghold_win32_hle_get_cp_info(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(stronghold_guest_read32(&memory, info_va, &max_char_size));
        assert(max_char_size == 4u);

        /* IsValidCodePage recognizes the installed ACP, OEMCP and UTF-8. */
        const uint32_t valid_pages[] = {0u, 1u, 1251u, 437u, 65001u};
        for (size_t i = 0u; i < sizeof(valid_pages) / sizeof(valid_pages[0]); ++i) {
            cpu.gpr[STRONGHOLD_X86_ESP] = sp;
            assert(stronghold_guest_write32(&memory, sp, ret));
            assert(stronghold_guest_write32(&memory, sp + 4u, valid_pages[i]));
            stronghold_win32_hle_is_valid_code_page(&cpu);
            assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
            assert(cpu.eip == ret && cpu.gpr[STRONGHOLD_X86_ESP] == sp + 8u);
        }
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, ret));
        assert(stronghold_guest_write32(&memory, sp + 4u, 99999u));
        stronghold_win32_hle_is_valid_code_page(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

        /* Unsupported code pages fail with ERROR_INVALID_PARAMETER. */
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, ret));
        assert(stronghold_guest_write32(&memory, sp + 4u, 99999u));
        assert(stronghold_guest_write32(&memory, sp + 8u, info_va));
        stronghold_win32_hle_get_cp_info(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        assert(cpu.eip == ret && cpu.gpr[STRONGHOLD_X86_ESP] == sp + 12u);
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, ret));
        stronghold_win32_hle_get_last_error(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 87u);

        /* CP_OEMCP (1) is CP437 and decodes 0x82 as U+00E9. */
        const uint8_t cp437_e_acute[] = {0x82u};
        assert(stronghold_guest_write_bytes(&memory, src_va, cp437_e_acute, sizeof(cp437_e_acute)));
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, ret));
        assert(stronghold_guest_write32(&memory, sp + 4u, 1u));
        assert(stronghold_guest_write32(&memory, sp + 8u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 12u, src_va));
        assert(stronghold_guest_write32(&memory, sp + 16u, 1u));
        assert(stronghold_guest_write32(&memory, sp + 20u, dst_va));
        assert(stronghold_guest_write32(&memory, sp + 24u, 1u));
        stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(stronghold_guest_read16(&memory, dst_va, &wide));
        assert(wide == 0x00E9u);

        /* CP_ACP (0) remains the original Russian Windows-1251 mapping. */
        const uint8_t cp1251_pe[] = {0xCFu};
        assert(stronghold_guest_write_bytes(&memory, src_va, cp1251_pe, sizeof(cp1251_pe)));
        cpu.gpr[STRONGHOLD_X86_ESP] = sp;
        assert(stronghold_guest_write32(&memory, sp, ret));
        assert(stronghold_guest_write32(&memory, sp + 4u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 8u, 0u));
        assert(stronghold_guest_write32(&memory, sp + 12u, src_va));
        assert(stronghold_guest_write32(&memory, sp + 16u, 1u));
        assert(stronghold_guest_write32(&memory, sp + 20u, dst_va));
        assert(stronghold_guest_write32(&memory, sp + 24u, 1u));
        stronghold_win32_hle_multi_byte_to_wide_char(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(stronghold_guest_read16(&memory, dst_va, &wide));
        assert(wide == 0x041Fu);
    }


    /* Reverse code-page conversion: sizing, NUL semantics, defaults and UTF-8. */
    {
        const uint32_t stack = 0x00400020u;
        const uint32_t ret = 0x00405390u;
        const uint32_t wide_va = 0x00400200u;
        const uint32_t out_va = 0x00400300u;
        const uint32_t default_va = 0x00400400u;
        const uint32_t used_va = 0x00400410u;
        const uint16_t russian_text[] = {
            0x041Fu, 0x0440u, 0x0438u, 0x0432u, 0x0435u, 0x0442u, 0x0000u
        };
        const uint8_t expected_cp1251[] = {
            0xCFu, 0xF0u, 0xE8u, 0xE2u, 0xE5u, 0xF2u, 0x00u
        };
        uint8_t byte = 0u;
        uint32_t used = 0u;

        for (size_t i = 0u; i < sizeof(russian_text) / sizeof(russian_text[0]); ++i)
            assert(stronghold_guest_write16(
                &memory, wide_va + (uint32_t)(i * 2u), russian_text[i]));

        /* CP_ACP=1251; cchWideChar=-1 includes the terminating NUL. */
        invoke_wide_char_to_multi_byte(
            &memory, &cpu, stack, ret, 0u, 0u, wide_va, UINT32_MAX,
            0u, 0u, 0u, used_va);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == sizeof(expected_cp1251));
        assert(cpu.eip == ret && cpu.gpr[STRONGHOLD_X86_ESP] == stack + 36u);
        assert(stronghold_guest_read32(&memory, used_va, &used) && used == 0u);

        invoke_wide_char_to_multi_byte(
            &memory, &cpu, stack, ret, 1251u, 0u, wide_va, UINT32_MAX,
            out_va, (uint32_t)sizeof(expected_cp1251), 0u, 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == sizeof(expected_cp1251));
        for (size_t i = 0u; i < sizeof(expected_cp1251); ++i) {
            assert(stronghold_guest_read8(
                &memory, out_va + (uint32_t)i, &byte));
            assert(byte == expected_cp1251[i]);
        }

        /* An unrepresentable supplementary character uses the caller default. */
        assert(stronghold_guest_write16(&memory, wide_va, 0xD83Du));
        assert(stronghold_guest_write16(&memory, wide_va + 2u, 0xDE00u));
        assert(stronghold_guest_write8(&memory, default_va, (uint8_t)'#'));
        invoke_wide_char_to_multi_byte(
            &memory, &cpu, stack, ret, 1251u, 0x400u, wide_va, 2u,
            0u, 0u, default_va, used_va);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(stronghold_guest_read32(&memory, used_va, &used) && used == 1u);
        assert(stronghold_guest_write32(&memory, used_va, 0u));
        invoke_wide_char_to_multi_byte(
            &memory, &cpu, stack, ret, 1251u, 0x400u, wide_va, 2u,
            out_va, 1u, default_va, used_va);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(stronghold_guest_read8(&memory, out_va, &byte) && byte == '#');
        assert(stronghold_guest_read32(&memory, used_va, &used) && used == 1u);

        /* The same valid surrogate pair encodes as four UTF-8 bytes. */
        invoke_wide_char_to_multi_byte(
            &memory, &cpu, stack, ret, 65001u, 0x80u, wide_va, 2u,
            0u, 0u, 0u, 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 4u);
        invoke_wide_char_to_multi_byte(
            &memory, &cpu, stack, ret, 65001u, 0x80u, wide_va, 2u,
            out_va, 4u, 0u, 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 4u);
        const uint8_t expected_utf8[] = {0xF0u, 0x9Fu, 0x98u, 0x80u};
        for (size_t i = 0u; i < sizeof(expected_utf8); ++i) {
            assert(stronghold_guest_read8(
                &memory, out_va + (uint32_t)i, &byte));
            assert(byte == expected_utf8[i]);
        }

        /* A lone UTF-16 surrogate fails in strict UTF-8 mode. */
        assert(stronghold_guest_write16(&memory, wide_va, 0xD800u));
        invoke_wide_char_to_multi_byte(
            &memory, &cpu, stack, ret, 65001u, 0x80u, wide_va, 1u,
            0u, 0u, 0u, 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        cpu.gpr[STRONGHOLD_X86_ESP] = stack;
        assert(stronghold_guest_write32(&memory, stack, ret));
        stronghold_win32_hle_get_last_error(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1113u);

        /* Positive capacities are byte counts; undersizing is atomic failure. */
        for (size_t i = 0u; i < sizeof(russian_text) / sizeof(russian_text[0]); ++i)
            assert(stronghold_guest_write16(
                &memory, wide_va + (uint32_t)(i * 2u), russian_text[i]));
        invoke_wide_char_to_multi_byte(
            &memory, &cpu, stack, ret, 1251u, 0u, wide_va, UINT32_MAX,
            out_va, 6u, 0u, 0u);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        cpu.gpr[STRONGHOLD_X86_ESP] = stack;
        assert(stronghold_guest_write32(&memory, stack, ret));
        stronghold_win32_hle_get_last_error(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 122u);
    }


    /* GetEnvironmentStringsW creates a UTF-16 MULTI_SZ guest block and frees
     * only the block it owns. Repeated gets share a ref-counted snapshot. */
    {
        enum {
            ENV_BASE = 0x00500000u,
            ENV_ARENA_SIZE = 0x4000u,
            ENV_HEAP_BASE = ENV_BASE + 0x1000u,
            ENV_HEAP_SIZE = 0x2000u
        };
        uint8_t env_arena[ENV_ARENA_SIZE] = {0};
        StrongholdGuestMemory env_memory;
        StrongholdGuestHeap env_heap;
        StrongholdGuestHeapBlock env_blocks[16];
        StrongholdWin32HleContext env_context;
        StrongholdX86CpuState env_cpu;
        const uint32_t env_stack = ENV_BASE + 0x100u;
        const uint32_t env_return = ENV_BASE + 0x200u;
        uint32_t env_wide = 0u;
        uint32_t allocation_size = 0u;
        uint16_t code_unit = 0u;

        assert(stronghold_guest_memory_init(
            &env_memory, env_arena, ENV_BASE, sizeof(env_arena)));
        assert(stronghold_guest_heap_init(
            &env_heap, &env_memory, ENV_HEAP_BASE, ENV_HEAP_SIZE,
            env_blocks, sizeof(env_blocks) / sizeof(env_blocks[0])));
        assert(stronghold_win32_hle_context_init(
            &env_context, &env_memory));
        assert(stronghold_win32_hle_attach_process_heap(
            &env_context, &env_heap, 0xE0001000u));
        stronghold_x86_cpu_reset(&env_cpu);
        env_cpu.host_context = &env_context;
        env_cpu.gpr[STRONGHOLD_X86_ESP] = env_stack;
        assert(stronghold_guest_write32(
            &env_memory, env_stack, env_return));
        stronghold_win32_hle_get_environment_strings_w(&env_cpu);
        env_wide = env_cpu.gpr[STRONGHOLD_X86_EAX];
        assert(env_wide != 0u);
        assert(env_cpu.exception_code == 0u);
        assert(env_cpu.eip == env_return);
        assert(stronghold_guest_heap_size(
            &env_heap, env_wide, &allocation_size));
        assert(allocation_size == env_context.environment_w_size);
        assert(stronghold_guest_read16(&env_memory, env_wide, &code_unit));
        assert(code_unit == 'C');
        assert(stronghold_guest_read16(
            &env_memory, env_wide + 2u, &code_unit));
        assert(code_unit == 'O');

        /* Find the required terminating UTF-16 double NUL inside allocation. */
        bool found_double_nul = false;
        for (uint32_t i = 0u; i + 1u < allocation_size / 2u; ++i) {
            uint16_t current = 0u, next = 1u;
            assert(stronghold_guest_read16(
                &env_memory, env_wide + i * 2u, &current));
            assert(stronghold_guest_read16(
                &env_memory, env_wide + (i + 1u) * 2u, &next));
            if (current == 0u && next == 0u) {
                found_double_nul = true;
                break;
            }
        }
        assert(found_double_nul);

        /* Second Get shares the same immutable snapshot and increments refs. */
        env_cpu.gpr[STRONGHOLD_X86_ESP] = env_stack;
        assert(stronghold_guest_write32(
            &env_memory, env_stack, env_return));
        stronghold_win32_hle_get_environment_strings_w(&env_cpu);
        assert(env_cpu.gpr[STRONGHOLD_X86_EAX] == env_wide);
        assert(env_context.environment_w_refcount == 2u);

        env_cpu.gpr[STRONGHOLD_X86_ESP] = env_stack;
        assert(stronghold_guest_write32(
            &env_memory, env_stack, env_return));
        assert(stronghold_guest_write32(
            &env_memory, env_stack + 4u, env_wide));
        stronghold_win32_hle_free_environment_strings_w(&env_cpu);
        assert(env_cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(env_context.environment_w_refcount == 1u);
        assert(stronghold_guest_heap_size(
            &env_heap, env_wide, &allocation_size));

        env_cpu.gpr[STRONGHOLD_X86_ESP] = env_stack;
        assert(stronghold_guest_write32(
            &env_memory, env_stack, env_return));
        assert(stronghold_guest_write32(
            &env_memory, env_stack + 4u, env_wide));
        stronghold_win32_hle_free_environment_strings_w(&env_cpu);
        assert(env_cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(env_context.environment_w_guest_va == 0u);
        assert(!stronghold_guest_heap_size(
            &env_heap, env_wide, &allocation_size));

        /* A stale/foreign pointer is rejected and cannot free other heap data. */
        env_cpu.gpr[STRONGHOLD_X86_ESP] = env_stack;
        assert(stronghold_guest_write32(
            &env_memory, env_stack, env_return));
        assert(stronghold_guest_write32(
            &env_memory, env_stack + 4u, env_wide));
        stronghold_win32_hle_free_environment_strings_w(&env_cpu);
        assert(env_cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
        env_cpu.gpr[STRONGHOLD_X86_ESP] = env_stack;
        assert(stronghold_guest_write32(
            &env_memory, env_stack, env_return));
        stronghold_win32_hle_get_last_error(&env_cpu);
        assert(env_cpu.gpr[STRONGHOLD_X86_EAX] == 6u);
    }


    /* Unicode NLS APIs: Russian locale data, mapping, CTYPE1 and comparison. */
    {
        const uint32_t stack = 0x00400020u;
        const uint32_t ret = 0x00405400u;
        const uint32_t source = 0x00400600u;
        const uint32_t destination = 0x00400700u;
        const uint32_t type_destination = 0x00400800u;
        uint16_t value = 0u;
        uint32_t number = 0u;

        /* GetLocaleInfoW returns UTF-16 code units (including NUL). */
        const uint32_t locale_size_args[] = {0x0419u, 0x0004u, 0u, 0u};
        prepare_stdcall(&memory,&cpu,stack,ret,locale_size_args,4u);
        stronghold_win32_hle_get_locale_info_w(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 8u);
        const uint32_t locale_data_args[] = {
            0x0419u, 0x0004u, destination, 8u
        };
        prepare_stdcall(&memory,&cpu,stack,ret,locale_data_args,4u);
        stronghold_win32_hle_get_locale_info_w(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 8u);
        assert(stronghold_guest_read16(&memory,destination,&value));
        assert(value == 0x0440u);
        assert(stronghold_guest_read16(&memory,destination+12u,&value));
        assert(value == 0x0439u);
        assert(stronghold_guest_read16(&memory,destination+14u,&value));
        assert(value == 0u);

        /* LOCALE_RETURN_NUMBER reports a 2-WCHAR-sized DWORD buffer. */
        const uint32_t numeric_args[] = {
            0x0419u, 0x20000009u, destination, 2u
        };
        prepare_stdcall(&memory,&cpu,stack,ret,numeric_args,4u);
        stronghold_win32_hle_get_locale_info_w(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 2u);
        assert(stronghold_guest_read32(&memory,destination,&number));
        assert(number == 0x0419u);

        /* LCMapStringW lowercases Russian Cyrillic, preserving character count. */
        const uint16_t upper[] = {
            0x041Fu,0x0420u,0x0418u,0x0412u,0x0415u,0x0422u
        };
        for(size_t i=0u;i<sizeof(upper)/sizeof(upper[0]);++i)
            assert(stronghold_guest_write16(&memory,source+(uint32_t)i*2u,upper[i]));
        const uint32_t map_size_args[] = {
            0x0419u,0x00000100u,source,6u,0u,0u
        };
        prepare_stdcall(&memory,&cpu,stack,ret,map_size_args,6u);
        stronghold_win32_hle_lcmap_string_w(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 6u);
        const uint32_t map_args[] = {
            0x0419u,0x00000100u,source,6u,destination,6u
        };
        prepare_stdcall(&memory,&cpu,stack,ret,map_args,6u);
        stronghold_win32_hle_lcmap_string_w(&cpu);
        const uint16_t lower[] = {
            0x043Fu,0x0440u,0x0438u,0x0432u,0x0435u,0x0442u
        };
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 6u);
        for(size_t i=0u;i<sizeof(lower)/sizeof(lower[0]);++i){
            assert(stronghold_guest_read16(&memory,destination+(uint32_t)i*2u,&value));
            assert(value == lower[i]);
        }

        /* GetStringTypeW emits one C1 word for each WCHAR, including NUL. */
        const uint16_t ctype_source[] = {
            0x0410u,0x0430u,(uint16_t)'5',(uint16_t)'!',(uint16_t)' ',0u
        };
        for(size_t i=0u;i<sizeof(ctype_source)/sizeof(ctype_source[0]);++i)
            assert(stronghold_guest_write16(
                &memory,source+(uint32_t)i*2u,ctype_source[i]));
        const uint32_t ctype_args[] = {
            1u,source,UINT32_MAX,type_destination
        };
        prepare_stdcall(&memory,&cpu,stack,ret,ctype_args,4u);
        stronghold_win32_hle_get_string_type_w(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
        assert(stronghold_guest_read16(&memory,type_destination,&value));
        assert(value == 0x0101u);
        assert(stronghold_guest_read16(&memory,type_destination+2u,&value));
        assert(value == 0x0102u);
        assert(stronghold_guest_read16(&memory,type_destination+4u,&value));
        assert(value == 0x0084u);
        assert(stronghold_guest_read16(&memory,type_destination+6u,&value));
        assert(value == 0x0010u);
        assert(stronghold_guest_read16(&memory,type_destination+8u,&value));
        assert(value == 0x0048u);
        assert(stronghold_guest_read16(&memory,type_destination+10u,&value));
        assert(value == 0x0020u);

        /* CompareStringW uses a Unicode-aware simple case fold for Russian. */
        assert(stronghold_guest_write16(&memory,source,0x041Fu));
        assert(stronghold_guest_write16(&memory,source+2u,0x0440u));
        assert(stronghold_guest_write16(&memory,source+8u,0x043Fu));
        assert(stronghold_guest_write16(&memory,source+10u,0x0440u));
        const uint32_t compare_args[] = {
            0x0419u,1u,source,2u,source+8u,2u
        };
        prepare_stdcall(&memory,&cpu,stack,ret,compare_args,6u);
        stronghold_win32_hle_compare_string_w(&cpu);
        assert(cpu.gpr[STRONGHOLD_X86_EAX] == 2u);
    }

    puts("win32_hle: PASS");
    return 0;
}
