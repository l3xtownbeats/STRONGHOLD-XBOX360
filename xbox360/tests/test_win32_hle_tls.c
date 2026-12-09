#include "win32_hle.h"
#include "win32_imports.h"
#include "recomp_dispatch.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void bind_api(StrongholdWin32ImportTable *imports,
                     StrongholdRecompDispatch *dispatch,
                     const char *name, uint32_t va,
                     StrongholdRecompFunction function)
{
    assert(stronghold_win32_import_bind_name(
        imports, "KERNEL32.dll", name, va) == STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_recomp_bind(dispatch, va, function) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
}

static void invoke(StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory,
                   const StrongholdRecompDispatch *dispatch, uint32_t va,
                   const uint32_t *args, size_t count)
{
    const uint32_t stack = 0x00400080u;
    assert(stronghold_guest_write32(memory, stack, 0x00403000u));
    for (size_t i = 0u; i < count; ++i)
        assert(stronghold_guest_write32(
            memory, stack + 4u + (uint32_t)i * 4u, args[i]));
    cpu->eip = va;
    cpu->gpr[STRONGHOLD_X86_ESP] = stack;
    assert(stronghold_recomp_step(dispatch, cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->eip == 0x00403000u);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] ==
           stack + 4u + (uint32_t)count * 4u);
}

int main(void)
{
    uint8_t arena[256] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    StrongholdWin32ImportBinding import_storage[11];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[11];
    StrongholdRecompDispatch dispatch;
    uint32_t args[2], tls_index = UINT32_MAX;

    assert(stronghold_guest_memory_init(&memory, arena, 0x00400000u,
                                        sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    assert(stronghold_win32_import_table_init(&imports, import_storage, 11u));
    assert(stronghold_recomp_dispatch_init(&dispatch, dispatch_storage, 11u));
    bind_api(&imports, &dispatch, "TlsAlloc", 0x00400040u,
             stronghold_win32_hle_tls_alloc);
    bind_api(&imports, &dispatch, "TlsFree", 0x00400044u,
             stronghold_win32_hle_tls_free);
    bind_api(&imports, &dispatch, "TlsGetValue", 0x00400048u,
             stronghold_win32_hle_tls_get_value);
    bind_api(&imports, &dispatch, "TlsSetValue", 0x0040004Cu,
             stronghold_win32_hle_tls_set_value);
    bind_api(&imports, &dispatch, "GetCurrentThreadId", 0x00400050u,
             stronghold_win32_hle_get_current_thread_id);
    bind_api(&imports, &dispatch, "GetCurrentProcessId", 0x00400054u,
             stronghold_win32_hle_get_current_process_id);
    bind_api(&imports, &dispatch, "GetLastError", 0x00400058u,
             stronghold_win32_hle_get_last_error);
    bind_api(&imports, &dispatch, "FlsAlloc", 0x0040005Cu, stronghold_win32_hle_fls_alloc);
    bind_api(&imports, &dispatch, "FlsFree", 0x00400060u, stronghold_win32_hle_fls_free);
    bind_api(&imports, &dispatch, "FlsGetValue", 0x00400064u, stronghold_win32_hle_fls_get_value);
    bind_api(&imports, &dispatch, "FlsSetValue", 0x00400068u, stronghold_win32_hle_fls_set_value);

    stronghold_x86_cpu_reset(&cpu);
    cpu.host_context = &context;
    cpu.thread_id = 42u;
    invoke(&cpu, &memory, &dispatch, 0x00400040u, NULL, 0u);
    tls_index = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(tls_index == 0u);
    assert(context.tls_diagnostics.alloc_calls == 1u);
    assert(context.tls_diagnostics.alloc_entry_eip == 0x00400040u);
    assert(context.tls_diagnostics.alloc_entry_esp == 0x00400080u);
    assert(context.tls_diagnostics.alloc_return_address == 0x00403000u);

    args[0] = tls_index; args[1] = 0x12345678u;
    invoke(&cpu, &memory, &dispatch, 0x0040004Cu, args, 2u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    args[0] = tls_index;
    invoke(&cpu, &memory, &dispatch, 0x00400048u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x12345678u);

    cpu.thread_id = 43u;
    invoke(&cpu, &memory, &dispatch, 0x00400048u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    args[0] = tls_index; args[1] = 0xAABBCCDDu;
    invoke(&cpu, &memory, &dispatch, 0x0040004Cu, args, 2u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    invoke(&cpu, &memory, &dispatch, 0x00400048u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0xAABBCCDDu);

    cpu.thread_id = 42u;
    args[0] = tls_index;
    invoke(&cpu, &memory, &dispatch, 0x00400048u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x12345678u);
    invoke(&cpu, &memory, &dispatch, 0x00400044u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    invoke(&cpu, &memory, &dispatch, 0x00400048u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    invoke(&cpu, &memory, &dispatch, 0x00400058u, NULL, 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 87u);
    cpu.thread_id = 43u;
    invoke(&cpu, &memory, &dispatch, 0x00400058u, NULL, 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    cpu.thread_id = 42u;
    invoke(&cpu, &memory, &dispatch, 0x00400058u, NULL, 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 87u);

    invoke(&cpu, &memory, &dispatch, 0x00400050u, NULL, 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 42u);
    invoke(&cpu, &memory, &dispatch, 0x00400054u, NULL, 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);

    invoke(&cpu, &memory, &dispatch, 0x00400040u, NULL, 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    args[0] = UINT32_MAX;
    invoke(&cpu, &memory, &dispatch, 0x00400044u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    /* Equal numeric indices must still address independent TLS/FLS values. */
    /* TLS index 0 is already allocated by the preceding TlsAlloc call. */
    const uint32_t independent_tls_index = 0u;
    args[0] = 0x00402000u; /* Preserve the registered cleanup callback. */
    invoke(&cpu, &memory, &dispatch, 0x0040005Cu, args, 1u);
    const uint32_t fls_index = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(independent_tls_index == 0u && fls_index == 0u);
    assert(context.fls_callbacks[fls_index] == 0x00402000u);
    args[0] = fls_index; args[1] = 0xCAFEBABEu;
    invoke(&cpu, &memory, &dispatch, 0x00400068u, args, 2u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    invoke(&cpu, &memory, &dispatch, 0x00400064u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0xCAFEBABEu);
    args[1] = 0x0BADF00Du;
    invoke(&cpu, &memory, &dispatch, 0x0040004Cu, args, 2u);
    invoke(&cpu, &memory, &dispatch, 0x00400048u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x0BADF00Du);
    invoke(&cpu, &memory, &dispatch, 0x00400064u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0xCAFEBABEu);

    /* Releasing either namespace must not release the equal index in the other. */
    args[0] = independent_tls_index;
    invoke(&cpu, &memory, &dispatch, 0x00400044u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    args[0] = fls_index;
    invoke(&cpu, &memory, &dispatch, 0x00400064u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0xCAFEBABEu);

    invoke(&cpu, &memory, &dispatch, 0x00400040u, NULL, 0u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == independent_tls_index);
    /* A TLS allocation with the same numeric index must not erase FLS state. */
    assert(context.fls_callbacks[fls_index] == 0x00402000u);
    args[0] = independent_tls_index; args[1] = 0x11223344u;
    invoke(&cpu, &memory, &dispatch, 0x0040004Cu, args, 2u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    args[0] = fls_index;
    invoke(&cpu, &memory, &dispatch, 0x00400060u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    invoke(&cpu, &memory, &dispatch, 0x00400048u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x11223344u);
    invoke(&cpu, &memory, &dispatch, 0x00400064u, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    puts("win32_hle_tls: PASS");
    return 0;
}
