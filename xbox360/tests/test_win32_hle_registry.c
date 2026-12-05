#include "win32_hle_registry.h"

#include "guest_memory.h"
#include "pe32_image.h"
#include "recomp_cpu.h"
#include "win32_hle.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool fake_clock_read(void *user, uint64_t *now_us)
{
    if (user == NULL || now_us == NULL)
        return false;
    *now_us = *(const uint64_t *)user;
    return true;
}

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
    uint32_t get_last_error_va = 0u, set_last_error_va = 0u;\n    uint32_t get_tick_count_va = 0u, qpc_va = 0u, qpf_va = 0u;\n    uint64_t fake_now_us = UINT64_C(12345678), clock_probe = 0u;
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
    (void)strcpy(import.module, "KERNEL32.dll");
    (void)strcpy(import.name, "GetTickCount");
    assert(stronghold_win32_import_resolve(&imports, &import, &get_tick_count_va));
    (void)strcpy(import.name, "QueryPerformanceCounter");
    assert(stronghold_win32_import_resolve(&imports, &import, &qpc_va));
    (void)strcpy(import.name, "QueryPerformanceFrequency");
    assert(stronghold_win32_import_resolve(&imports, &import, &qpf_va));
    assert(get_tick_count_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                               30u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(qpc_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                     31u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(qpf_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                     32u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(time_get_time_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                               29u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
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

    /* Kernel32 timing APIs share the same microsecond clock source. */
    stronghold_win32_hle_set_clock(&context, fake_clock_read, &fake_now_us,
                                   NULL, NULL);
    cpu.esp = 0x1020u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408000u));
    cpu.eip = get_tick_count_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 12345u);
    assert(cpu.eip == 0x00408000u && cpu.esp == 0x1024u);

    cpu.esp = 0x1028u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408100u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x1040u));
    cpu.eip = qpc_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 1u);
    assert(stronghold_guest_read64(&memory, 0x1040u, &clock_probe));
    assert(clock_probe == fake_now_us);
    assert(cpu.eip == 0x00408100u && cpu.esp == 0x1030u);

    cpu.esp = 0x1034u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408200u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x1048u));
    cpu.eip = qpf_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 1u);
    assert(stronghold_guest_read64(&memory, 0x1048u, &clock_probe));
    assert(clock_probe == UINT64_C(1000000));
    assert(cpu.eip == 0x00408200u && cpu.esp == 0x103Cu);

    /* A bad QPC output pointer faults before the stdcall return is consumed. */
    cpu.esp = 0x1040u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408300u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x2000u));
    cpu.eax = 0x13572468u;
    cpu.eip = qpc_va;
    cpu.exception_code = 0u;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
    assert(cpu.eax == 0x13572468u);
    assert(cpu.eip == qpc_va && cpu.esp == 0x1040u);

    /* Clock unavailability is explicit and does not fabricate a timestamp. */
    stronghold_win32_hle_set_clock(&context, NULL, NULL, NULL, NULL);
    cpu.esp = 0x1050u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408400u));
    cpu.eip = get_tick_count_va;
    cpu.exception_code = 0u;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE);
    assert(cpu.eip == get_tick_count_va && cpu.esp == 0x1050u);

    puts("win32_hle_registry: PASS");
    return 0;
}
