#include "win32_hle_registry.h"

#include "guest_memory.h"
#include "pe32_image.h"
#include "recomp_cpu.h"
#include "win32_hle.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t arena[128] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    StrongholdWin32ImportBinding import_storage[STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdRecompDispatch dispatch;
    StrongholdPe32Import import = { 0 };
    StrongholdPe32Import pe_imports[3] = { 0 };
    StrongholdWin32HleRegistryResult registry_result;
    uint32_t get_last_error_va = 0u, set_last_error_va = 0u;
    uint32_t iat_probe = 0u;
    size_t unresolved_index = SIZE_MAX;
    size_t registered = 0u;

    assert(stronghold_guest_memory_init(&memory, arena, 0x1000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_dispatch_init(&dispatch, dispatch_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS) != 0);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.host_context = &context;
    assert(stronghold_win32_import_table_init(&imports, import_storage,
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));

    registry_result = stronghold_win32_hle_register_implemented(
        &imports, &dispatch, STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE, &registered);
    assert(registry_result == STRONGHOLD_WIN32_HLE_REGISTRY_OK);
    assert(registered == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);
    assert(imports.count == registered);
    assert(dispatch.count == registered);

    (void)strcpy(import.module, "KERNEL32.dll");
    (void)strcpy(import.name, "GetLastError");
    assert(stronghold_win32_import_resolve(&imports, &import, &get_last_error_va));
    (void)strcpy(import.name, "SetLastError");
    assert(stronghold_win32_import_resolve(&imports, &import, &set_last_error_va));
    (void)strcpy(import.module, "winmm.dll");
    (void)strcpy(import.name, "timeGetTime");
    uint32_t time_get_time_va = 0u;
    assert(stronghold_win32_import_resolve(&imports, &import, &time_get_time_va));
    assert(time_get_time_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                               24u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(get_last_error_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE);
    assert(set_last_error_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                               STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    (void)strcpy(import.name, "CreateFileA");
    assert(!stronghold_win32_import_resolve(&imports, &import, &get_last_error_va));

    (void)strcpy(pe_imports[0].module, "KERNEL32.dll");
    (void)strcpy(pe_imports[0].name, "GetLastError");
    pe_imports[0].iat_guest_va = 0x1060u;
    (void)strcpy(pe_imports[1].module, "kernel32.DLL");
    (void)strcpy(pe_imports[1].name, "SetLastError");
    pe_imports[1].iat_guest_va = 0x1064u;
    (void)strcpy(pe_imports[2].module, "WINMM.dll");
    (void)strcpy(pe_imports[2].name, "timeGetTime");
    pe_imports[2].iat_guest_va = 0x1068u;

    /* The real PE IAT binder consumes the registry output. Known imports are
       both patched to the registered guest stubs. */
    assert(stronghold_guest_write32(&memory, 0x1060u, 0x11111111u));
    assert(stronghold_guest_write32(&memory, 0x1064u, 0x22222222u));
    assert(stronghold_guest_write32(&memory, 0x1068u, 0x33333333u));
    assert(stronghold_win32_bind_pe_imports(
        &memory, pe_imports, 3u, &imports, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved_index == SIZE_MAX);
    assert(stronghold_guest_read32(&memory, 0x1060u, &iat_probe));
    assert(iat_probe == get_last_error_va);
    assert(stronghold_guest_read32(&memory, 0x1064u, &iat_probe));
    assert(iat_probe == set_last_error_va);
    assert(stronghold_guest_read32(&memory, 0x1068u, &iat_probe));
    assert(iat_probe == time_get_time_va);

    /* A single unimplemented symbol aborts binding before any IAT slot is
       changed; the registry does not silently substitute a success stub. */
    (void)strcpy(pe_imports[1].name, "CreateFileA");
    assert(stronghold_guest_write32(&memory, 0x1060u, 0x33333333u));
    assert(stronghold_guest_write32(&memory, 0x1064u, 0x44444444u));
    assert(stronghold_guest_write32(&memory, 0x1068u, 0x55555555u));
    assert(stronghold_win32_bind_pe_imports(
        &memory, pe_imports, 3u, &imports, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_UNRESOLVED);
    assert(unresolved_index == 1u);
    assert(stronghold_guest_read32(&memory, 0x1060u, &iat_probe));
    assert(iat_probe == 0x33333333u);
    assert(stronghold_guest_read32(&memory, 0x1064u, &iat_probe));
    assert(iat_probe == 0x44444444u);
    assert(stronghold_guest_read32(&memory, 0x1068u, &iat_probe));
    assert(iat_probe == 0x55555555u);

    context.last_error = 0x1234u;
    cpu.esp = 0x1008u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00401234u));
    cpu.eip = get_last_error_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 0x1234u);
    assert(cpu.eip == 0x00401234u);
    assert(cpu.esp == 0x100Cu);
    assert(cpu.exception_code == 0u);

    cpu.esp = 0x1010u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00405678u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0xA1B2C3D4u));
    cpu.eip = set_last_error_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(context.tls_threads[0].active);
    assert(context.tls_threads[0].last_error == 0xA1B2C3D4u);
    assert(cpu.eip == 0x00405678u);
    assert(cpu.esp == 0x1018u);
    assert(cpu.exception_code == 0u);

    puts("win32_hle_registry: PASS");
    return 0;
}
