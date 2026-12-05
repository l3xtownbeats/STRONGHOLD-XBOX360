#include "win32_hle_registry.h"

#include "win32_hle.h"

typedef struct {
    const char *module;
    const char *name;
    StrongholdRecompFunction function;
} StrongholdWin32HleExport;

static const StrongholdWin32HleExport exports[] = {
    { "KERNEL32.dll", "GetLastError", stronghold_win32_hle_get_last_error },
    { "KERNEL32.dll", "SetLastError", stronghold_win32_hle_set_last_error },
    { "KERNEL32.dll", "GetProcessHeap", stronghold_win32_hle_get_process_heap },
    { "KERNEL32.dll", "HeapCreate", stronghold_win32_hle_heap_create },
    { "KERNEL32.dll", "HeapDestroy", stronghold_win32_hle_heap_destroy },
    { "KERNEL32.dll", "TlsAlloc", stronghold_win32_hle_tls_alloc },
    { "KERNEL32.dll", "TlsFree", stronghold_win32_hle_tls_free },
    { "KERNEL32.dll", "TlsGetValue", stronghold_win32_hle_tls_get_value },
    { "KERNEL32.dll", "TlsSetValue", stronghold_win32_hle_tls_set_value },
    { "KERNEL32.dll", "GetCurrentThreadId", stronghold_win32_hle_get_current_thread_id },
    { "KERNEL32.dll", "GetCurrentProcessId", stronghold_win32_hle_get_current_process_id },
    { "KERNEL32.dll", "GetACP", stronghold_win32_hle_get_acp },
    { "KERNEL32.dll", "GetOEMCP", stronghold_win32_hle_get_oemcp },
    { "KERNEL32.dll", "GetUserDefaultLCID", stronghold_win32_hle_get_user_default_lcid },
    { "KERNEL32.dll", "GetSystemDefaultLCID", stronghold_win32_hle_get_system_default_lcid },
    { "KERNEL32.dll", "GetVersionExA", stronghold_win32_hle_get_version_ex_a },
    { "KERNEL32.dll", "GetSystemTimeAsFileTime", stronghold_win32_hle_get_system_time_as_file_time },
    { "KERNEL32.dll", "GetSystemDirectoryA", stronghold_win32_hle_get_system_directory_a },
    { "KERNEL32.dll", "GetWindowsDirectoryA", stronghold_win32_hle_get_windows_directory_a },
    { "KERNEL32.dll", "GetTimeZoneInformation", stronghold_win32_hle_get_time_zone_information },
    { "KERNEL32.dll", "GetFileAttributesA", stronghold_win32_hle_get_file_attributes_a },
    { "KERNEL32.dll", "GetSystemInfo", stronghold_win32_hle_get_system_info },
    { "KERNEL32.dll", "GetVersion", stronghold_win32_hle_get_version },
    { "KERNEL32.dll", "AreFileApisANSI", stronghold_win32_hle_are_file_apis_ansi },
    { "KERNEL32.dll", "GetThreadLocale", stronghold_win32_hle_get_thread_locale },
    { "KERNEL32.dll", "GetUserDefaultLangID", stronghold_win32_hle_get_user_default_lang_id },
    { "KERNEL32.dll", "GetSystemDefaultLangID", stronghold_win32_hle_get_system_default_lang_id },
    { "KERNEL32.dll", "Sleep", stronghold_win32_hle_sleep },
    { "KERNEL32.dll", "SleepEx", stronghold_win32_hle_sleep_ex },
    { "KERNEL32.dll", "SwitchToThread", stronghold_win32_hle_switch_to_thread },
    { "KERNEL32.dll", "GetCurrentThread", stronghold_win32_hle_get_current_thread },
    { "KERNEL32.dll", "GetConsoleCP", stronghold_win32_hle_get_console_cp },
    { "KERNEL32.dll", "GetConsoleOutputCP", stronghold_win32_hle_get_console_output_cp },
    { "KERNEL32.dll", "SetHandleCount", stronghold_win32_hle_set_handle_count },
    { "KERNEL32.dll", "SetUnhandledExceptionFilter", stronghold_win32_hle_set_unhandled_exception_filter },
    { "KERNEL32.dll", "UnhandledExceptionFilter", stronghold_win32_hle_unhandled_exception_filter },
    { "KERNEL32.dll", "ExitProcess", stronghold_win32_hle_exit_process },
    { "KERNEL32.dll", "IsDebuggerPresent", stronghold_win32_hle_is_debugger_present },
    { "KERNEL32.dll", "InterlockedIncrement", stronghold_win32_hle_interlocked_increment },
    { "KERNEL32.dll", "InterlockedDecrement", stronghold_win32_hle_interlocked_decrement },
    { "KERNEL32.dll", "InterlockedExchange", stronghold_win32_hle_interlocked_exchange },
    { "KERNEL32.dll", "InitializeCriticalSection", stronghold_win32_hle_initialize_critical_section },
    { "KERNEL32.dll", "DeleteCriticalSection", stronghold_win32_hle_delete_critical_section },
    { "KERNEL32.dll", "EnterCriticalSection", stronghold_win32_hle_enter_critical_section },
    { "KERNEL32.dll", "LeaveCriticalSection", stronghold_win32_hle_leave_critical_section },
    { "KERNEL32.dll", "HeapAlloc", stronghold_win32_hle_heap_alloc },
    { "KERNEL32.dll", "HeapFree", stronghold_win32_hle_heap_free },
    { "KERNEL32.dll", "HeapReAlloc", stronghold_win32_hle_heap_realloc },
    { "KERNEL32.dll", "HeapSize", stronghold_win32_hle_heap_size },
    { "KERNEL32.dll", "VirtualAlloc", stronghold_win32_hle_virtual_alloc },
    { "KERNEL32.dll", "VirtualFree", stronghold_win32_hle_virtual_free },
    { "KERNEL32.dll", "GlobalAlloc", stronghold_win32_hle_global_alloc },
    { "KERNEL32.dll", "GlobalFree", stronghold_win32_hle_global_free },
    { "KERNEL32.dll", "GlobalLock", stronghold_win32_hle_global_lock },
    { "KERNEL32.dll", "GlobalUnlock", stronghold_win32_hle_global_unlock },
    { "KERNEL32.dll", "GlobalHandle", stronghold_win32_hle_global_handle },
    { "KERNEL32.dll", "GetEnvironmentStrings", stronghold_win32_hle_get_environment_strings_a },
    { "KERNEL32.dll", "FreeEnvironmentStringsA", stronghold_win32_hle_free_environment_strings_a },
    { "KERNEL32.dll", "CloseHandle", stronghold_win32_hle_close_handle },
    { "KERNEL32.dll", "SetStdHandle", stronghold_win32_hle_set_std_handle },
    { "KERNEL32.dll", "GetStdHandle", stronghold_win32_hle_get_std_handle },
    { "KERNEL32.dll", "GetCurrentProcess", stronghold_win32_hle_get_current_process },
    { "KERNEL32.dll", "GetModuleHandleA", stronghold_win32_hle_get_module_handle_a },
    { "KERNEL32.dll", "GetModuleFileNameA", stronghold_win32_hle_get_module_file_name_a },
    { "KERNEL32.dll", "CreateMutexA", stronghold_win32_hle_create_mutex_a },
    { "USER32.dll", "MessageBoxA", stronghold_win32_hle_message_box_a },
    { "KERNEL32.dll", "SetCurrentDirectoryA", stronghold_win32_hle_set_current_directory_a },
    { "KERNEL32.dll", "GetStartupInfoA", stronghold_win32_hle_get_startup_info_a },
    { "KERNEL32.dll", "GetCommandLineA", stronghold_win32_hle_get_command_line_a },
    { "KERNEL32.dll", "CreateFileA", stronghold_win32_hle_create_file_a },
    { "KERNEL32.dll", "ReadFile", stronghold_win32_hle_read_file },
    { "KERNEL32.dll", "WriteFile", stronghold_win32_hle_write_file },
    { "KERNEL32.dll", "SetFilePointer", stronghold_win32_hle_set_file_pointer },
    { "KERNEL32.dll", "SetEndOfFile", stronghold_win32_hle_set_end_of_file },
    { "KERNEL32.dll", "FlushFileBuffers", stronghold_win32_hle_flush_file_buffers },
    { "KERNEL32.dll", "GetFileType", stronghold_win32_hle_get_file_type },

};

StrongholdWin32HleRegistryResult stronghold_win32_hle_register_implemented(
    StrongholdWin32ImportTable *imports,
    StrongholdRecompDispatch *dispatch,
    uint32_t guest_stub_base,
    uint32_t guest_stub_stride,
    size_t *registered_count)
{
    const size_t export_count = sizeof(exports) / sizeof(exports[0]);

    if (registered_count != NULL)
        *registered_count = 0u;
    if (imports == NULL || dispatch == NULL ||
        guest_stub_base == 0u || guest_stub_stride < 4u ||
        imports->count != 0u || dispatch->count != 0u)
        return STRONGHOLD_WIN32_HLE_REGISTRY_INVALID;
    if (imports->capacity < export_count ||
        dispatch->capacity < export_count)
        return STRONGHOLD_WIN32_HLE_REGISTRY_CAPACITY;
    if (imports->bindings == NULL || dispatch->entries == NULL)
        return STRONGHOLD_WIN32_HLE_REGISTRY_INVALID;

    if ((uint64_t)guest_stub_base +
        (uint64_t)(export_count - 1u) * guest_stub_stride > UINT32_MAX)
        return STRONGHOLD_WIN32_HLE_REGISTRY_INVALID;

    for (size_t i = 0u; i < export_count; ++i) {
        const uint32_t stub_va =
            guest_stub_base + (uint32_t)(i * guest_stub_stride);
        if (stronghold_win32_import_bind_name(
                imports, exports[i].module, exports[i].name, stub_va) !=
                STRONGHOLD_WIN32_IMPORT_OK)
            return STRONGHOLD_WIN32_HLE_REGISTRY_BIND_FAILED;
        if (stronghold_recomp_bind(
                dispatch, stub_va, exports[i].function) !=
                STRONGHOLD_RECOMP_DISPATCH_OK)
            return STRONGHOLD_WIN32_HLE_REGISTRY_BIND_FAILED;
    }

    if (registered_count != NULL)
        *registered_count = export_count;
    return STRONGHOLD_WIN32_HLE_REGISTRY_OK;
}
