#include "win32_hle_registry.h"

#include "clock_hle.h"
#include "guest_memory.h"
#include "pe32_image.h"
#include "recomp_cpu.h"
#include "win32_hle.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

enum {
    TEST_CLOCK_HLE_IMPORTS = 9,
    TEST_TOTAL_HLE_IMPORTS =
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS + TEST_CLOCK_HLE_IMPORTS
};

typedef struct {
    uint32_t closed_handle, close_calls, close_error;
    bool close_success;
    uint32_t std_handle_type, std_handle_value, std_handle_calls;
    bool std_handle_success;
    uint32_t std_handle_error;
} FakeHandleOps;
static bool fake_close_handle(void *user,uint32_t handle,uint32_t *error){
    FakeHandleOps *f=(FakeHandleOps*)user; f->closed_handle=handle; ++f->close_calls;
    *error=f->close_error; return f->close_success;
}
static bool fake_set_std_handle(void *user,uint32_t type,uint32_t handle,uint32_t *error){
    FakeHandleOps *f=(FakeHandleOps*)user; f->std_handle_type=type; f->std_handle_value=handle;
    ++f->std_handle_calls; *error=f->std_handle_error; return f->std_handle_success;
}

static bool fake_clock_read(void *user, uint64_t *now_us)
{
    if (user == NULL || now_us == NULL)
        return false;
    *now_us = *(const uint64_t *)user;
    return true;
}

int main(void)
{
    uint8_t arena[256] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    StrongholdWin32ImportBinding import_storage[TEST_TOTAL_HLE_IMPORTS];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[TEST_TOTAL_HLE_IMPORTS];
    StrongholdRecompDispatch dispatch;
    StrongholdPe32Import import = { 0 };
    StrongholdPe32Import pe_imports[3] = { 0 };
    StrongholdWin32HleRegistryResult registry_result;
    /* Derive WinMM guest stub addresses from the registry export count.
     * This remains correct when additional Kernel32 HLE exports are added. */
    enum {
        CLOCK_STUB_BASE =
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
            STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS *
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE
    };
    StrongholdClockHleStubAddresses clock_stubs = {
        .get_tick_count = CLOCK_STUB_BASE,
        .query_performance_counter = CLOCK_STUB_BASE +
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE,
        .query_performance_frequency = CLOCK_STUB_BASE +
            2u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE,
        .time_get_time = CLOCK_STUB_BASE +
            3u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE,
        .time_begin_period = CLOCK_STUB_BASE +
            4u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE,
        .time_end_period = CLOCK_STUB_BASE +
            5u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE,
        .time_get_dev_caps = CLOCK_STUB_BASE +
            6u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE,
        .time_set_event = CLOCK_STUB_BASE +
            7u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE,
        .time_kill_event = CLOCK_STUB_BASE +
            8u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE
    };
    uint32_t direct_draw_create_va = 0u;
    uint32_t get_last_error_va = 0u, set_last_error_va = 0u;
    uint32_t raise_exception_va = 0u, rtl_unwind_va = 0u;
    uint32_t fls_alloc_va = 0u, fls_free_va = 0u;
    uint32_t fls_get_value_va = 0u, fls_set_value_va = 0u;
    uint32_t get_tick_count_va = 0u, qpc_va = 0u, qpf_va = 0u;
    uint32_t time_get_time_va = 0u, iat_probe = 0u;
    uint32_t create_file_va = 0u, read_file_va = 0u;
    uint32_t write_file_va = 0u, set_file_pointer_va = 0u;
    uint32_t load_library_va = 0u, free_library_va = 0u;
    uint32_t close_handle_va = 0u, set_std_handle_va = 0u;
    uint32_t get_std_handle_va = 0u, get_current_process_va = 0u;
    uint32_t get_startup_info_va = 0u, get_module_file_name_va = 0u, get_command_line_va = 0u;
    uint32_t set_current_directory_va = 0u;
    uint32_t create_mutex_va = 0u;
    uint32_t message_box_va = 0u;
    FakeHandleOps fake_handles = { .close_success = true, .std_handle_success = true };
    uint64_t fake_now_us = UINT64_C(12345678), clock_probe = 0u;
    size_t unresolved_index = SIZE_MAX;
    size_t registered = 0u;

    assert(stronghold_guest_memory_init(&memory, arena, 0x1000u,
                                        sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    assert(stronghold_win32_hle_set_main_module(
        &context, 0x00400000u, "Stronghold.exe"));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_dispatch_init(
        &dispatch, dispatch_storage, TEST_TOTAL_HLE_IMPORTS));
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.host_context = &context;
    stronghold_win32_hle_set_handle_ops(&context, fake_close_handle, fake_set_std_handle, &fake_handles);
    stronghold_win32_hle_set_standard_handles(
        &context, 0x11111111u, 0x22222222u, 0x33333333u);
    assert(stronghold_win32_import_table_init(
        &imports, import_storage, TEST_TOTAL_HLE_IMPORTS));

    registry_result = stronghold_win32_hle_register_implemented(
        &imports, &dispatch, STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE, &registered);
    assert(registry_result == STRONGHOLD_WIN32_HLE_REGISTRY_OK);
    assert(registered == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);
    assert(imports.count == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);
    assert(dispatch.count == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);
    assert(clock_stubs.get_tick_count ==
           STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
           STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS *
               STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);

    size_t clock_failed_index = SIZE_MAX;
    assert(stronghold_clock_hle_bind_imports(
        &imports, &dispatch, &clock_stubs, &clock_failed_index) ==
        STRONGHOLD_CLOCK_HLE_BIND_OK);
    assert(clock_failed_index == SIZE_MAX);
    assert(imports.count == TEST_TOTAL_HLE_IMPORTS);
    assert(dispatch.count == TEST_TOTAL_HLE_IMPORTS);

    (void)strcpy(import.module, "DDRAW.dll");
    (void)strcpy(import.name, "DirectDrawCreate");
    assert(stronghold_win32_import_resolve(
        &imports, &import, &direct_draw_create_va));
    assert(direct_draw_create_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
        STRONGHOLD_WIN32_HLE_DDRAW_CREATE_INDEX *
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);

    (void)strcpy(import.module, "KERNEL32.dll");
    (void)strcpy(import.name, "GetLastError");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &get_last_error_va));
    (void)strcpy(import.name, "SetLastError");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &set_last_error_va));
    (void)strcpy(import.name, "RaiseException");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &raise_exception_va));
    (void)strcpy(import.name, "RtlUnwind");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &rtl_unwind_va));
    (void)strcpy(import.name, "FlsAlloc");
    assert(stronghold_win32_import_resolve(&imports, &import, &fls_alloc_va));
    (void)strcpy(import.name, "FlsFree");
    assert(stronghold_win32_import_resolve(&imports, &import, &fls_free_va));
    (void)strcpy(import.name, "FlsGetValue");
    assert(stronghold_win32_import_resolve(
        &imports, &import, &fls_get_value_va));
    (void)strcpy(import.name, "FlsSetValue");
    assert(stronghold_win32_import_resolve(
        &imports, &import, &fls_set_value_va));
    (void)strcpy(import.name, "GetTickCount");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &get_tick_count_va));
    (void)strcpy(import.name, "QueryPerformanceCounter");
    assert(stronghold_win32_import_resolve(&imports, &import, &qpc_va));
    (void)strcpy(import.name, "QueryPerformanceFrequency");
    assert(stronghold_win32_import_resolve(&imports, &import, &qpf_va));
    (void)strcpy(import.name, "CloseHandle");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &close_handle_va));
    (void)strcpy(import.name, "SetStdHandle");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &set_std_handle_va));
    (void)strcpy(import.name, "GetStdHandle");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &get_std_handle_va));
    (void)strcpy(import.name, "GetCurrentProcess");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &get_current_process_va));
    (void)strcpy(import.name, "GetStartupInfoA");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &get_startup_info_va));
    (void)strcpy(import.name, "GetCommandLineA");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &get_command_line_va));
    (void)strcpy(import.name, "GetModuleFileNameA");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &get_module_file_name_va));
    (void)strcpy(import.name, "LoadLibraryA");
    assert(stronghold_win32_import_resolve(&imports, &import, &load_library_va));
    (void)strcpy(import.name, "FreeLibrary");
    assert(stronghold_win32_import_resolve(&imports, &import, &free_library_va));
    assert(load_library_va != 0u && free_library_va != 0u);
    (void)strcpy(import.name, "SetCurrentDirectoryA");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &set_current_directory_va));
    (void)strcpy(import.name, "CreateMutexA");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &create_mutex_va));
    (void)strcpy(import.module, "USER32.dll");
    (void)strcpy(import.name, "MessageBoxA");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &message_box_va));
    assert(get_last_error_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE);
    assert(set_last_error_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                               STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(rtl_unwind_va ==
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
        STRONGHOLD_WIN32_HLE_RTL_UNWIND_INDEX *
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(raise_exception_va ==
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
        STRONGHOLD_WIN32_HLE_RAISE_EXCEPTION_INDEX *
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(fls_alloc_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
        STRONGHOLD_WIN32_HLE_FLS_ALLOC_INDEX *
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(fls_free_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
        STRONGHOLD_WIN32_HLE_FLS_FREE_INDEX *
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(fls_get_value_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
        STRONGHOLD_WIN32_HLE_FLS_GET_VALUE_INDEX *
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(fls_set_value_va == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
        STRONGHOLD_WIN32_HLE_FLS_SET_VALUE_INDEX *
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
    assert(get_tick_count_va == clock_stubs.get_tick_count);
    assert(qpc_va == clock_stubs.query_performance_counter);
    assert(qpf_va == clock_stubs.query_performance_frequency);

    (void)strcpy(import.module, "KERNEL32.dll");
    (void)strcpy(import.name, "CreateFileA");
    assert(stronghold_win32_import_resolve(&imports, &import, &create_file_va));
    (void)strcpy(import.name, "ReadFile");
    assert(stronghold_win32_import_resolve(&imports, &import, &read_file_va));
    (void)strcpy(import.name, "WriteFile");
    assert(stronghold_win32_import_resolve(&imports, &import, &write_file_va));
    (void)strcpy(import.name, "SetFilePointer");
    assert(stronghold_win32_import_resolve(&imports, &import, &set_file_pointer_va));
    assert(create_file_va != 0u && read_file_va != 0u &&
           write_file_va != 0u && set_file_pointer_va != 0u);

    (void)strcpy(import.module, "WINMM.dll");
    (void)strcpy(import.name, "timeGetTime");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &time_get_time_va));
    assert(time_get_time_va == clock_stubs.time_get_time);
    (void)strcpy(import.module, "KERNEL32.dll");
    (void)strcpy(import.name, "CloseHandle");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &close_handle_va));
    (void)strcpy(import.name, "SetStdHandle");
    assert(stronghold_win32_import_resolve(&imports, &import,
                                           &set_std_handle_va));
    assert(close_handle_va != 0u && set_std_handle_va != 0u);
    (void)strcpy(import.module, "WINMM.dll");
    (void)strcpy(import.name, "CreateFileA");
    assert(!stronghold_win32_import_resolve(&imports, &import,
                                            &time_get_time_va));

    (void)strcpy(pe_imports[0].module, "KERNEL32.dll");
    (void)strcpy(pe_imports[0].name, "GetLastError");
    pe_imports[0].iat_guest_va = 0x1060u;
    (void)strcpy(pe_imports[1].module, "kernel32.DLL");
    (void)strcpy(pe_imports[1].name, "SetLastError");
    pe_imports[1].iat_guest_va = 0x1064u;
    (void)strcpy(pe_imports[2].module, "WINMM.dll");
    (void)strcpy(pe_imports[2].name, "timeGetTime");
    pe_imports[2].iat_guest_va = 0x1068u;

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

    /* A new file API import is resolved; an unimplemented process/sync API
     * still stays unresolved and leaves the IAT transaction untouched. */
    (void)strcpy(pe_imports[1].name, "CreateFileA");
    assert(stronghold_guest_write32(&memory, 0x1060u, 0x33333333u));
    assert(stronghold_guest_write32(&memory, 0x1064u, 0x44444444u));
    assert(stronghold_guest_write32(&memory, 0x1068u, 0x55555555u));
    assert(stronghold_win32_bind_pe_imports(
        &memory, pe_imports, 3u, &imports, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved_index == SIZE_MAX);
    assert(stronghold_guest_read32(&memory, 0x1064u, &iat_probe));
    assert(iat_probe == create_file_va);

    (void)strcpy(pe_imports[1].name, "CreateMutexA");
    assert(stronghold_win32_bind_pe_imports(
        &memory, pe_imports, 3u, &imports, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved_index == SIZE_MAX);
    assert(stronghold_guest_read32(&memory, 0x1064u, &iat_probe));
    assert(iat_probe == create_mutex_va);

    (void)strcpy(pe_imports[1].module, "USER32.dll");
    (void)strcpy(pe_imports[1].name, "MessageBoxA");
    assert(stronghold_guest_write32(&memory, 0x1060u, 0x33333333u));
    assert(stronghold_guest_write32(&memory, 0x1064u, 0x44444444u));
    assert(stronghold_guest_write32(&memory, 0x1068u, 0x55555555u));
    assert(stronghold_win32_bind_pe_imports(
        &memory, pe_imports, 3u, &imports, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved_index == SIZE_MAX);
    assert(stronghold_guest_read32(&memory, 0x1064u, &iat_probe));
    assert(iat_probe == message_box_va);

    /* MessageBoxA is now implemented; use an actually unsupported process
     * import to retain the unresolved-import transaction regression. */
    (void)strcpy(pe_imports[1].module, "KERNEL32.dll");
    (void)strcpy(pe_imports[1].name, "CreateProcessA");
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
    assert(cpu.eip == 0x00401234u && cpu.esp == 0x100Cu);

    cpu.esp = 0x1010u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00405678u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0xA1B2C3D4u));
    cpu.eip = set_last_error_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(context.tls_threads[0].active);
    assert(context.tls_threads[0].last_error == 0xA1B2C3D4u);
    assert(cpu.eip == 0x00405678u && cpu.esp == 0x1018u);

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
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408180u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0xDEADBEEFu));
    cpu.eip = close_handle_va;
    fake_handles.close_success = true;
    assert(stronghold_recomp_step(&dispatch, &cpu) == STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 1u && fake_handles.close_calls == 1u);
    assert(fake_handles.closed_handle == 0xDEADBEEFu);
    assert(cpu.eip == 0x00408180u && cpu.esp == 0x103Cu);

    cpu.esp = 0x1040u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408190u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0xCAFEBABEu));
    cpu.eip = close_handle_va;
    fake_handles.close_success = false; fake_handles.close_error = 6u;
    assert(stronghold_recomp_step(&dispatch, &cpu) == STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 0u && fake_handles.close_calls == 2u);
    assert(context.tls_threads[0].last_error == 6u);
    assert(cpu.eip == 0x00408190u && cpu.esp == 0x1048u);

    cpu.esp = 0x1048u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408198u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0xFFFFFFF5u));
    cpu.eip = get_std_handle_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 0x22222222u);
    assert(cpu.eip == 0x00408198u && cpu.esp == 0x1050u);

    cpu.esp = 0x104Cu;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x004081A0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0xFFFFFFF4u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 8u, 0xDEADBEEFu));
    cpu.eip = set_std_handle_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) == STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 1u && fake_handles.std_handle_calls == 1u);
    assert(fake_handles.std_handle_type == 0xFFFFFFF4u &&
           fake_handles.std_handle_value == 0xDEADBEEFu);
    assert(cpu.eip == 0x004081A0u && cpu.esp == 0x1058u);

    cpu.esp = 0x105Cu;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x004081B0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0xFFFFFFF4u));
    cpu.eip = get_std_handle_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 0xDEADBEEFu);
    assert(cpu.eip == 0x004081B0u && cpu.esp == 0x1064u);

    cpu.esp = 0x1068u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x004081C0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x12345678u));
    cpu.eip = get_std_handle_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == UINT32_MAX);
    assert(context.tls_threads[0].last_error == 87u);
    assert(cpu.eip == 0x004081C0u && cpu.esp == 0x1070u);

    cpu.esp = 0x1074u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x004081D0u));
    cpu.eip = get_current_process_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == UINT32_MAX);
    assert(cpu.eip == 0x004081D0u && cpu.esp == 0x1078u);

    /* Return the immutable process-start snapshot, not later SetStdHandle values. */
    assert(stronghold_guest_write32(&memory, 0x1080u, 0xAABBCCDDu));
    cpu.esp = 0x10D0u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x004081E0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x1080u));
    cpu.eip = get_startup_info_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eip == 0x004081E0u && cpu.esp == 0x10D8u);
    assert(stronghold_guest_read32(&memory, 0x1080u, &iat_probe));
    assert(iat_probe == 68u); /* STARTUPINFOA.cb */
    assert(stronghold_guest_read32(&memory, 0x1080u + 44u, &iat_probe));
    assert(iat_probe == 0x00000100u); /* STARTF_USESTDHANDLES */
    assert(stronghold_guest_read32(&memory, 0x1080u + 56u, &iat_probe));
    assert(iat_probe == 0x11111111u);
    assert(stronghold_guest_read32(&memory, 0x1080u + 60u, &iat_probe));
    assert(iat_probe == 0x22222222u);
    assert(stronghold_guest_read32(&memory, 0x1080u + 64u, &iat_probe));
    assert(iat_probe == 0x33333333u);

    /* NULL and the loaded image handle both identify the emulated main module. */
    cpu.esp = 0x1090u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x004081F0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 8u, 0x10A0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 12u, 128u));
    cpu.eip = get_module_file_name_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == (uint32_t)strlen("game:\\Stronghold.exe"));
    assert(cpu.eip == 0x004081F0u && cpu.esp == 0x10A0u);
    char executable_path[64] = {0};
    for (size_t i = 0u; i < sizeof(executable_path); ++i) {
        uint8_t value = 0u;
        assert(stronghold_guest_read8(
            &memory, 0x10A0u + (uint32_t)i, &value));
        executable_path[i] = (char)value;
        if (value == 0u)
            break;
    }
    assert(strcmp(executable_path, "game:\\Stronghold.exe") == 0);

    /* Small buffers are safely NUL-terminated and report insufficient space. */
    cpu.esp = 0x10B0u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408200u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x00400000u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 8u, 0x10A0u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 12u, 4u));
    cpu.eip = get_module_file_name_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 4u);
    assert(context.tls_threads[0].last_error == 122u);
    assert(stronghold_guest_read32(&memory, 0x10A0u, &iat_probe));
    assert(iat_probe == 0x006D6167u); /* "gam\\0" */

    static const char title_root[] = "game:\\";
    for (size_t i = 0u; i < sizeof(title_root); ++i)
        assert(stronghold_guest_write8(
            &memory, 0x1020u + (uint32_t)i, (uint8_t)title_root[i]));
    cpu.esp = 0x10D0u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408210u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x1020u));
    cpu.eip = set_current_directory_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 1u && context.current_directory_valid);
    assert(strcmp(context.current_directory, "game:\\") == 0);
    assert(cpu.eip == 0x00408210u && cpu.esp == 0x10D8u);

    /* Unverified subdirectories stay fail-closed instead of being accepted. */
    static const char unsupported_directory[] = "game:\\data";
    for (size_t i = 0u; i < sizeof(unsupported_directory); ++i)
        assert(stronghold_guest_write8(
            &memory, 0x1020u + (uint32_t)i,
            (uint8_t)unsupported_directory[i]));
    cpu.esp = 0x10E0u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408220u));
    assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x1020u));
    cpu.eip = set_current_directory_va;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 0u && context.current_directory_valid);
    assert(strcmp(context.current_directory, "game:\\") == 0);
    assert(context.tls_threads[0].last_error == 120u);
    assert(cpu.eip == 0x00408220u && cpu.esp == 0x10E8u);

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

    stronghold_win32_hle_set_clock(&context, NULL, NULL, NULL, NULL);
    cpu.esp = 0x1050u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408400u));
    cpu.eip = get_tick_count_va;
    cpu.exception_code = 0u;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE);
    assert(cpu.eip == get_tick_count_va && cpu.esp == 0x1050u);


    /* Offline-only Winsock and DirectPlay exports are bound by ordinal. */
    {
        const uint32_t ordinal_stub_base =
            STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
            STRONGHOLD_WIN32_HLE_NAMED_EXPORTS *
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE;
        uint32_t ordinal_stub = 0u;
        uint32_t output_value = UINT32_MAX;

        memset(&import, 0, sizeof(import));
        (void)strcpy(import.module, "WSOCK32.dll");
        import.by_ordinal = true;
        import.ordinal = 115u; /* WSAStartup */
        assert(stronghold_win32_import_resolve(&imports, &import,
                                               &ordinal_stub));
        assert(ordinal_stub == ordinal_stub_base +
            2u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
        cpu.esp = 0x10A0u;
        assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408500u));
        assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x0101u));
        assert(stronghold_guest_write32(&memory, cpu.esp + 8u, 0x10D0u));
        cpu.eip = ordinal_stub;
        assert(stronghold_recomp_step(&dispatch, &cpu) ==
               STRONGHOLD_RECOMP_DISPATCH_OK);
        assert(cpu.eax == 10091u);
        assert(cpu.eip == 0x00408500u && cpu.esp == 0x10ACu);

        memset(&import, 0, sizeof(import));
        (void)strcpy(import.module, "DPLAYX.dll");
        import.by_ordinal = true;
        import.ordinal = 1u; /* DirectPlayCreate */
        assert(stronghold_win32_import_resolve(&imports, &import,
                                               &ordinal_stub));
        assert(ordinal_stub == ordinal_stub_base +
            4u * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
        assert(stronghold_guest_write32(&memory, 0x10D0u, UINT32_MAX));
        cpu.esp = 0x10A0u;
        assert(stronghold_guest_write32(&memory, cpu.esp, 0x00408510u));
        assert(stronghold_guest_write32(&memory, cpu.esp + 4u, 0x10C0u));
        assert(stronghold_guest_write32(&memory, cpu.esp + 8u, 0x10D0u));
        assert(stronghold_guest_write32(&memory, cpu.esp + 12u, 0u));
        cpu.eip = ordinal_stub;
        assert(stronghold_recomp_step(&dispatch, &cpu) ==
               STRONGHOLD_RECOMP_DISPATCH_OK);
        assert(cpu.eax == 0x887700FAu);
        assert(cpu.eip == 0x00408510u && cpu.esp == 0x10B0u);
        assert(stronghold_guest_read32(&memory, 0x10D0u, &output_value));
        assert(output_value == 0u);

        memset(&import, 0, sizeof(import));
        (void)strcpy(import.module, "ole32.dll");
        (void)strcpy(import.name, "CoInitialize");
        assert(stronghold_win32_import_resolve(&imports, &import,
                                               &ordinal_stub));
        assert(ordinal_stub == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
            STRONGHOLD_WIN32_HLE_COINITIALIZE_INDEX * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);

        (void)strcpy(import.name, "CoCreateInstance");
        assert(stronghold_win32_import_resolve(&imports, &import,
                                               &ordinal_stub));
        assert(ordinal_stub == STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
            STRONGHOLD_WIN32_HLE_COCREATEINSTANCE_INDEX * STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);

        /* Every imported Miles symbol is bound, but the handlers deliberately
         * select the original game's audio-disabled path. */
        {
            static const char *const mss32_names[] = {
                "_AIL_close_stream@4",
                "_AIL_set_redist_directory@4",
                "_AIL_startup@0",
                "_AIL_waveOutOpen@16",
                "_AIL_allocate_sample_handle@4",
                "_AIL_minimum_sample_buffer_size@12",
                "_AIL_mem_alloc_lock@4",
                "_AIL_init_sample@4",
                "_AIL_set_sample_type@12",
                "_AIL_stream_status@4",
                "_AIL_set_sample_playback_rate@8",
                "_AIL_open_stream@12",
                "_AIL_set_stream_loop_count@8",
                "_AIL_start_stream@4",
                "_AIL_sample_buffer_ready@4",
                "_AIL_load_sample_buffer@16",
                "_AIL_release_sample_handle@4",
                "_AIL_mem_free_lock@4",
                "_AIL_close_digital_driver@4",
                "_AIL_shutdown@0",
                "_AIL_resume_sample@4",
                "_AIL_pause_stream@8",
                "_AIL_stop_sample@4",
                "_AIL_set_named_sample_file@20",
                "_AIL_start_sample@4",
                "_AIL_set_sample_pan@8",
                "_AIL_set_sample_loop_count@8",
                "_AIL_file_read@8",
                "_AIL_file_size@4",
                "_AIL_set_sample_volume@8",
                "_AIL_set_stream_volume@8",
                "_AIL_sample_status@4",
                "_AIL_end_sample@4",
                "_AIL_set_sample_adpcm_block_size@8"
            };
            for (size_t i = 0u;
                 i < sizeof(mss32_names) / sizeof(mss32_names[0]); ++i) {
                memset(&import, 0, sizeof(import));
                (void)strcpy(import.module, "mss32.dll");
                (void)strcpy(import.name, mss32_names[i]);
                assert(stronghold_win32_import_resolve(
                    &imports, &import, &ordinal_stub));
            }
            memset(&import, 0, sizeof(import));
            (void)strcpy(import.module, "mss32.dll");
            (void)strcpy(import.name, "_AIL_waveOutOpen@16");
            assert(stronghold_win32_import_resolve(
                &imports, &import, &ordinal_stub));
            assert(ordinal_stub ==
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                STRONGHOLD_WIN32_HLE_MSS32_WAVEOUTOPEN_INDEX *
                    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
        }

        /* Bink is bound in explicit no-video mode: BinkOpen returns NULL,
         * and the immediate pre-null-check BinkSetVolume call is null-safe. */
        {
            static const char *const bink_names[] = {
                "_BinkOpenMiles@4",
                "_BinkSetSoundSystem@8",
                "_BinkClose@4",
                "_BinkOpen@8",
                "_BinkSetVolume@12",
                "_BinkDoFrame@4",
                "_BinkPause@8",
                "_BinkDDSurfaceType@4",
                "_BinkCopyToBuffer@28",
                "_BinkNextFrame@4",
                "_BinkWait@4"
            };
            for (size_t i = 0u;
                 i < sizeof(bink_names) / sizeof(bink_names[0]); ++i) {
                memset(&import, 0, sizeof(import));
                (void)strcpy(import.module, "binkw32.dll");
                (void)strcpy(import.name, bink_names[i]);
                assert(stronghold_win32_import_resolve(
                    &imports, &import, &ordinal_stub));
            }
            memset(&import, 0, sizeof(import));
            (void)strcpy(import.module, "binkw32.dll");
            (void)strcpy(import.name, "_BinkOpen@8");
            assert(stronghold_win32_import_resolve(
                &imports, &import, &ordinal_stub));
            assert(ordinal_stub ==
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                STRONGHOLD_WIN32_HLE_BINK_OPEN_INDEX *
                    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
            (void)strcpy(import.name, "_BinkSetVolume@12");
            assert(stronghold_win32_import_resolve(
                &imports, &import, &ordinal_stub));
            assert(ordinal_stub ==
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                STRONGHOLD_WIN32_HLE_BINK_SET_VOLUME_INDEX *
                    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
        }

        /* Optional platform services are unavailable, not fabricated. */
        {
            static const struct {
                const char *module;
                const char *name;
            } optional_names[] = {
                { "comdlg32.dll", "GetOpenFileNameA" },
                { "comdlg32.dll", "GetSaveFileNameA" },
                { "ADVAPI32.dll", "RegOpenKeyExA" },
                { "ADVAPI32.dll", "RegQueryValueExA" },
                { "ADVAPI32.dll", "RegCloseKey" },
                { "SHELL32.dll", "ShellExecuteA" },
                { "ole32.dll", "CoUninitialize" },
                { "WSOCK32.dll", "gethostbyname" },
                { "WSOCK32.dll", "gethostname" },
                { "WSOCK32.dll", "WSAStartup" },
                { "WSOCK32.dll", "WSACleanup" }
            };
            for (size_t i = 0u;
                 i < sizeof(optional_names) / sizeof(optional_names[0]); ++i) {
                memset(&import, 0, sizeof(import));
                (void)strcpy(import.module, optional_names[i].module);
                (void)strcpy(import.name, optional_names[i].name);
                assert(stronghold_win32_import_resolve(
                    &imports, &import, &ordinal_stub));
            }
            memset(&import, 0, sizeof(import));
            (void)strcpy(import.module, "comdlg32.dll");
            (void)strcpy(import.name, "GetOpenFileNameA");
            assert(stronghold_win32_import_resolve(
                &imports, &import, &ordinal_stub));
            assert(ordinal_stub ==
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                STRONGHOLD_WIN32_HLE_COMDLG_GETOPEN_INDEX *
                    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
            (void)strcpy(import.module, "ADVAPI32.dll");
            (void)strcpy(import.name, "RegOpenKeyExA");
            assert(stronghold_win32_import_resolve(
                &imports, &import, &ordinal_stub));
            assert(ordinal_stub ==
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                STRONGHOLD_WIN32_HLE_ADVAPI_REGOPEN_INDEX *
                    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
            (void)strcpy(import.module, "SHELL32.dll");
            (void)strcpy(import.name, "ShellExecuteA");
            assert(stronghold_win32_import_resolve(
                &imports, &import, &ordinal_stub));
            assert(ordinal_stub ==
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                STRONGHOLD_WIN32_HLE_SHELL_EXECUTE_INDEX *
                    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
            (void)strcpy(import.module, "ole32.dll");
            (void)strcpy(import.name, "CoUninitialize");
            assert(stronghold_win32_import_resolve(
                &imports, &import, &ordinal_stub));
            assert(ordinal_stub ==
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                STRONGHOLD_WIN32_HLE_OLE_COUNINITIALIZE_INDEX *
                    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
            memset(&import, 0, sizeof(import));
            (void)strcpy(import.module, "SHFOLDER.dll");
            (void)strcpy(import.name, "SHGetFolderPathA");
            assert(stronghold_win32_import_resolve(
                &imports, &import, &ordinal_stub));
            assert(ordinal_stub ==
                STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE +
                STRONGHOLD_WIN32_HLE_SHFOLDER_GETPATH_INDEX *
                    STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE);
        }
    }


    {
        enum {
            SYNTHETIC_BASE = 0x01800000u,
            SYNTHETIC_MEMORY_SIZE =
                STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE * 4u,
            SYNTHETIC_DISPATCH_CAPACITY = 512u
        };
        uint8_t synthetic_arena[SYNTHETIC_MEMORY_SIZE] = {0};
        StrongholdGuestMemory synthetic_memory;
        StrongholdPe32Image synthetic_image;
        StrongholdRecompEntry synthetic_entries[SYNTHETIC_DISPATCH_CAPACITY];
        StrongholdRecompDispatch synthetic_dispatch;
        uint16_t mz = 0u;
        uint32_t pe_offset = 0u;
        uint32_t pe_signature = 0u;
        uint32_t function_count = 0u;
        uint32_t names_rva = 0u;
        uint32_t first_va = 0u;
        uint32_t get_proc_va = 0u;
        char previous[STRONGHOLD_PE32_SYMBOL_NAME_BYTES] = {0};

        assert(stronghold_guest_memory_init(
            &synthetic_memory, synthetic_arena, SYNTHETIC_BASE,
            sizeof(synthetic_arena)));
        assert(stronghold_recomp_dispatch_init(
            &synthetic_dispatch, synthetic_entries,
            SYNTHETIC_DISPATCH_CAPACITY));
        assert(stronghold_win32_hle_build_synthetic_module(
            &synthetic_memory, &synthetic_dispatch, "kernel32.dll",
            SYNTHETIC_BASE, &synthetic_image) ==
            STRONGHOLD_WIN32_HLE_REGISTRY_OK);
        assert(stronghold_guest_read16(&synthetic_memory,SYNTHETIC_BASE,&mz));
        assert(mz==0x5A4Du);
        assert(stronghold_guest_read32(
            &synthetic_memory,SYNTHETIC_BASE+0x3Cu,&pe_offset));
        assert(pe_offset==0x80u);
        assert(stronghold_guest_read32(
            &synthetic_memory,SYNTHETIC_BASE+pe_offset,&pe_signature));
        assert(pe_signature==0x00004550u);
        assert(synthetic_image.machine==STRONGHOLD_PE32_MACHINE_I386);
        assert(synthetic_image.image_base==SYNTHETIC_BASE);
        assert(synthetic_image.section_count==1u);
        assert(stronghold_guest_read32(
            &synthetic_memory,SYNTHETIC_BASE+0x1014u,&function_count));
        assert(function_count>0u && function_count<256u);
        assert(stronghold_guest_read32(
            &synthetic_memory,SYNTHETIC_BASE+0x1020u,&names_rva));

        for(uint32_t i=0u;i<function_count;++i){
            uint32_t name_rva=0u;
            char current[STRONGHOLD_PE32_SYMBOL_NAME_BYTES]={0};
            assert(stronghold_guest_read32(
                &synthetic_memory,SYNTHETIC_BASE+names_rva+i*4u,&name_rva));
            assert(stronghold_guest_read_bytes(
                &synthetic_memory,SYNTHETIC_BASE+name_rva,
                current,sizeof(current)));
            assert(current[0]!='\0');
            if(i!=0u)assert(strcmp(previous,current)<0);
            (void)strcpy(previous,current);
        }
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"GetProcAddress",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(get_proc_va>=SYNTHETIC_BASE+
            STRONGHOLD_WIN32_HLE_SYNTHETIC_STUB_RVA);
        assert(get_proc_va<SYNTHETIC_BASE+
            STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"GetCPInfo",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"IsValidCodePage",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"WideCharToMultiByte",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"GetEnvironmentStringsW",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"FreeEnvironmentStringsW",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"GetLocaleInfoW",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"LCMapStringW",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"GetStringTypeW",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"CompareStringW",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"CreateFileW",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"WriteConsoleW",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_ordinal(
            &synthetic_memory,&synthetic_image,1u,&first_va)==
            STRONGHOLD_PE32_EXPORT_FOUND);
        assert(first_va>=SYNTHETIC_BASE+
            STRONGHOLD_WIN32_HLE_SYNTHETIC_STUB_RVA);
        assert(synthetic_dispatch.count==function_count);

        {
            StrongholdWin32HleContext local_context;
            StrongholdX86CpuState local_cpu;
            uint32_t get_last_error_va = 0u;
            uint32_t is_processor_feature_present_va = 0u;
            uint32_t encode_pointer_va = 0u;
            uint32_t decode_pointer_va = 0u;
            uint32_t initialize_critical_section_and_spin_count_va = 0u;
            const uint32_t guest_stack = SYNTHETIC_BASE + 0x1F000u;
            const uint32_t critical_section_va = SYNTHETIC_BASE + 0x1E000u;
            const uint32_t return_va = 0x00401234u;
            assert(stronghold_win32_hle_context_init(
                &local_context,&synthetic_memory));
            assert(stronghold_pe32_find_export_by_name(
                &synthetic_memory,&synthetic_image,"GetLastError",
                &get_last_error_va)==STRONGHOLD_PE32_EXPORT_FOUND);
            stronghold_x86_cpu_reset(&local_cpu);
            local_cpu.host_context=&local_context;
            local_cpu.eip=get_last_error_va;
            local_cpu.esp=guest_stack;
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack,return_va));
            assert(stronghold_recomp_step(
                &synthetic_dispatch,&local_cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
            assert(local_cpu.exception_code==0u);
            assert(local_cpu.eip==return_va);
            assert(local_cpu.esp==guest_stack+4u);
            assert(local_cpu.gpr[STRONGHOLD_X86_EAX]==0u);

            /* The guest CRT dynamically resolves this Kernel32 API during
             * startup; verify both export discovery and stdcall execution. */
            assert(stronghold_pe32_find_export_by_name(
                &synthetic_memory,&synthetic_image,"IsProcessorFeaturePresent",
                &is_processor_feature_present_va)==STRONGHOLD_PE32_EXPORT_FOUND);
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack,return_va));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+4u,0u));
            local_cpu.esp=guest_stack;
            local_cpu.eip=is_processor_feature_present_va;
            assert(stronghold_recomp_step(
                &synthetic_dispatch,&local_cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
            assert(local_cpu.exception_code==0u);
            assert(local_cpu.eip==return_va);
            assert(local_cpu.esp==guest_stack+8u);
            assert(local_cpu.gpr[STRONGHOLD_X86_EAX]==0u);

            /* The synthetic Kernel32 PE must expose both halves of the pair,
             * and each export must reach the matching guest stdcall handler. */
            assert(stronghold_pe32_find_export_by_name(
                &synthetic_memory,&synthetic_image,"EncodePointer",
                &encode_pointer_va)==STRONGHOLD_PE32_EXPORT_FOUND);
            assert(stronghold_pe32_find_export_by_name(
                &synthetic_memory,&synthetic_image,"DecodePointer",
                &decode_pointer_va)==STRONGHOLD_PE32_EXPORT_FOUND);
            assert(stronghold_pe32_find_export_by_name(
                &synthetic_memory,&synthetic_image,
                "InitializeCriticalSectionAndSpinCount",
                &initialize_critical_section_and_spin_count_va)==
                STRONGHOLD_PE32_EXPORT_FOUND);
            uint32_t synthetic_fls_alloc_va=0u, synthetic_fls_free_va=0u;
            uint32_t synthetic_fls_get_value_va=0u, synthetic_fls_set_value_va=0u;
            const uint32_t fls_callback=0x0053F03Bu;
            assert(stronghold_pe32_find_export_by_name(
                &synthetic_memory,&synthetic_image,"FlsAlloc",
                &synthetic_fls_alloc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
            assert(stronghold_pe32_find_export_by_name(
                &synthetic_memory,&synthetic_image,"FlsFree",
                &synthetic_fls_free_va)==STRONGHOLD_PE32_EXPORT_FOUND);
            assert(stronghold_pe32_find_export_by_name(
                &synthetic_memory,&synthetic_image,"FlsGetValue",
                &synthetic_fls_get_value_va)==STRONGHOLD_PE32_EXPORT_FOUND);
            assert(stronghold_pe32_find_export_by_name(
                &synthetic_memory,&synthetic_image,"FlsSetValue",
                &synthetic_fls_set_value_va)==STRONGHOLD_PE32_EXPORT_FOUND);

            /* Exercise the synthetic export stubs, not just name lookup. */
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack,return_va));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+4u,fls_callback));
            local_cpu.esp=guest_stack;
            local_cpu.eip=synthetic_fls_alloc_va;
            assert(stronghold_recomp_step(
                &synthetic_dispatch,&local_cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
            assert(local_cpu.exception_code==0u);
            assert(local_cpu.eip==return_va);
            assert(local_cpu.esp==guest_stack+8u);
            assert(local_cpu.gpr[STRONGHOLD_X86_EAX]==0u);
            assert(local_context.fls_callbacks[0]==fls_callback);

            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack,return_va));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+4u,0u));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+8u,0x02001060u));
            local_cpu.esp=guest_stack;
            local_cpu.eip=synthetic_fls_set_value_va;
            assert(stronghold_recomp_step(
                &synthetic_dispatch,&local_cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
            assert(local_cpu.exception_code==0u);
            assert(local_cpu.eip==return_va);
            assert(local_cpu.esp==guest_stack+12u);
            assert(local_cpu.gpr[STRONGHOLD_X86_EAX]==1u);

            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack,return_va));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+4u,0u));
            local_cpu.esp=guest_stack;
            local_cpu.eip=synthetic_fls_get_value_va;
            assert(stronghold_recomp_step(
                &synthetic_dispatch,&local_cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
            assert(local_cpu.exception_code==0u);
            assert(local_cpu.eip==return_va);
            assert(local_cpu.esp==guest_stack+8u);
            assert(local_cpu.gpr[STRONGHOLD_X86_EAX]==0x02001060u);

            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack,return_va));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+4u,0u));
            local_cpu.esp=guest_stack;
            local_cpu.eip=synthetic_fls_free_va;
            assert(stronghold_recomp_step(
                &synthetic_dispatch,&local_cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
            assert(local_cpu.exception_code==0u);
            assert(local_cpu.eip==return_va);
            assert(local_cpu.esp==guest_stack+8u);
            assert(local_cpu.gpr[STRONGHOLD_X86_EAX]==1u);
            assert(local_context.fls_callbacks[0]==0u);
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack,return_va));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+4u,0x0053EE75u));
            local_cpu.esp=guest_stack;
            local_cpu.eip=encode_pointer_va;
            assert(stronghold_recomp_step(
                &synthetic_dispatch,&local_cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
            assert(local_cpu.exception_code==0u);
            assert(local_cpu.eip==return_va);
            assert(local_cpu.esp==guest_stack+8u);
            const uint32_t encoded=local_cpu.gpr[STRONGHOLD_X86_EAX];
            assert(encoded==0x0053EE75u);

            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack,return_va));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+4u,encoded));
            local_cpu.esp=guest_stack;
            local_cpu.eip=decode_pointer_va;
            assert(stronghold_recomp_step(
                &synthetic_dispatch,&local_cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
            assert(local_cpu.exception_code==0u);
            assert(local_cpu.eip==return_va);
            assert(local_cpu.esp==guest_stack+8u);
            assert(local_cpu.gpr[STRONGHOLD_X86_EAX]==0x0053EE75u);

            /* The CRT dynamically probes InitializeCriticalSectionAndSpinCount
             * while bringing up its lock table. Verify the real stdcall ABI. */
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack,return_va));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+4u,critical_section_va));
            assert(stronghold_guest_write32(
                &synthetic_memory,guest_stack+8u,4000u));
            local_cpu.esp=guest_stack;
            local_cpu.eip=initialize_critical_section_and_spin_count_va;
            assert(stronghold_recomp_step(
                &synthetic_dispatch,&local_cpu)==STRONGHOLD_RECOMP_DISPATCH_OK);
            assert(local_cpu.exception_code==0u);
            assert(local_cpu.eip==return_va);
            assert(local_cpu.esp==guest_stack+12u);
            assert(local_cpu.gpr[STRONGHOLD_X86_EAX]==1u);
            uint32_t cs_value=0u;
            assert(stronghold_guest_read32(
                &synthetic_memory,critical_section_va,&cs_value));
            assert(cs_value==0u);
            assert(stronghold_guest_read32(
                &synthetic_memory,critical_section_va+4u,&cs_value));
            assert(cs_value==UINT32_MAX);
            assert(stronghold_guest_read32(
                &synthetic_memory,critical_section_va+8u,&cs_value));
            assert(cs_value==0u);
            assert(stronghold_guest_read32(
                &synthetic_memory,critical_section_va+12u,&cs_value));
            assert(cs_value==0u);
        }

        assert(stronghold_win32_hle_build_synthetic_module(
            &synthetic_memory,&synthetic_dispatch,"user32.dll",
            SYNTHETIC_BASE+STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE,
            &synthetic_image)==STRONGHOLD_WIN32_HLE_REGISTRY_OK);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"SetWindowLongA",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(synthetic_dispatch.count>function_count);

        assert(stronghold_win32_hle_build_synthetic_module(
            &synthetic_memory,&synthetic_dispatch,"winmm.dll",
            SYNTHETIC_BASE+2u*STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE,
            &synthetic_image)==STRONGHOLD_WIN32_HLE_REGISTRY_OK);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"timeGetTime",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"timeSetEvent",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);

        assert(stronghold_win32_hle_build_synthetic_module(
            &synthetic_memory,&synthetic_dispatch,"ntdll.dll",
            SYNTHETIC_BASE+3u*STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE,
            &synthetic_image)==STRONGHOLD_WIN32_HLE_REGISTRY_OK);
        assert(stronghold_pe32_find_export_by_name(
            &synthetic_memory,&synthetic_image,"LdrUnloadDll",
            &get_proc_va)==STRONGHOLD_PE32_EXPORT_FOUND);
    }

    puts("win32_hle_registry: PASS");
    return 0;
}
