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
    { "KERNEL32.dll", "MultiByteToWideChar", stronghold_win32_hle_multi_byte_to_wide_char },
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
    { "KERNEL32.dll", "GetConsoleMode", stronghold_win32_hle_get_console_mode },
    { "KERNEL32.dll", "SetEnvironmentVariableA", stronghold_win32_hle_set_environment_variable_a },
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
    { "USER32.dll", "RegisterClassA", stronghold_user32_hle_register_class_a },
    { "USER32.dll", "CreateWindowExA", stronghold_user32_hle_create_window_ex_a },
    { "USER32.dll", "DestroyWindow", stronghold_user32_hle_destroy_window },
    { "USER32.dll", "ShowWindow", stronghold_user32_hle_show_window },
    { "USER32.dll", "UpdateWindow", stronghold_user32_hle_update_window },
    { "USER32.dll", "PeekMessageA", stronghold_user32_hle_peek_message_a },
    { "USER32.dll", "WaitMessage", stronghold_user32_hle_wait_message },
    { "USER32.dll", "PostMessageA", stronghold_user32_hle_post_message_a },
    { "USER32.dll", "GetMessageA", stronghold_user32_hle_get_message_a },
    { "USER32.dll", "DispatchMessageA", stronghold_user32_hle_dispatch_message_a },
    { "USER32.dll", "TranslateMessage", stronghold_user32_hle_translate_message },
    { "USER32.dll", "DefWindowProcA", stronghold_user32_hle_def_window_proc_a },
    { "USER32.dll", "SetFocus", stronghold_user32_hle_set_focus },
    { "USER32.dll", "GetFocus", stronghold_user32_hle_get_focus },
    { "USER32.dll", "GetForegroundWindow", stronghold_user32_hle_get_foreground_window },
    { "USER32.dll", "GetActiveWindow", stronghold_user32_hle_get_active_window },
    { "USER32.dll", "GetSystemMetrics", stronghold_user32_hle_get_system_metrics },
    { "USER32.dll", "GetCursorPos", stronghold_user32_hle_get_cursor_pos },
    { "USER32.dll", "SetCursorPos", stronghold_user32_hle_set_cursor_pos },
    { "USER32.dll", "SetCursor", stronghold_user32_hle_set_cursor },
    { "USER32.dll", "LoadCursorFromFileA", stronghold_user32_hle_load_cursor_from_file_a },
    { "USER32.dll", "SetWindowPos", stronghold_user32_hle_set_window_pos },
    { "USER32.dll", "SetRect", stronghold_user32_hle_set_rect },
    { "USER32.dll", "ClientToScreen", stronghold_user32_hle_client_to_screen },
    { "USER32.dll", "GetAsyncKeyState", stronghold_user32_hle_get_async_key_state },
    { "USER32.dll", "GetDC", stronghold_user32_hle_get_dc },
    { "USER32.dll", "ReleaseDC", stronghold_user32_hle_release_dc },
    { "USER32.dll", "BeginPaint", stronghold_user32_hle_begin_paint },
    { "USER32.dll", "EndPaint", stronghold_user32_hle_end_paint },
    { "USER32.dll", "GetClientRect", stronghold_user32_hle_get_client_rect },
    { "USER32.dll", "GetWindowRect", stronghold_user32_hle_get_window_rect },
    { "USER32.dll", "AdjustWindowRect", stronghold_user32_hle_adjust_window_rect },
    { "USER32.dll", "GetWindowLongA", stronghold_user32_hle_get_window_long_a },
    { "USER32.dll", "SetWindowLongA", stronghold_user32_hle_set_window_long_a },
    { "USER32.dll", "SetWindowTextA", stronghold_user32_hle_set_window_text_a },
    { "USER32.dll", "IsWindow", stronghold_user32_hle_is_window },
    { "USER32.dll", "IsWindowVisible", stronghold_user32_hle_is_window_visible },
    { "USER32.dll", "IsIconic", stronghold_user32_hle_is_iconic },
    { "USER32.dll", "GetDesktopWindow", stronghold_user32_hle_get_desktop_window },
    { "USER32.dll", "SetForegroundWindow", stronghold_user32_hle_set_foreground_window },
    { "USER32.dll", "GetMenu", stronghold_user32_hle_get_menu },
    { "USER32.dll", "ChangeDisplaySettingsA", stronghold_user32_hle_change_display_settings_a },
    { "USER32.dll", "InvalidateRect", stronghold_user32_hle_invalidate_rect },
    { "USER32.dll", "ValidateRect", stronghold_user32_hle_validate_rect },
    { "USER32.dll", "RegisterWindowMessageA", stronghold_user32_hle_register_window_message_a },
    { "USER32.dll", "LoadCursorA", stronghold_user32_hle_load_cursor_a },
    { "USER32.dll", "LoadIconA", stronghold_user32_hle_load_icon_a },
    { "USER32.dll", "PostQuitMessage", stronghold_user32_hle_post_quit_message },
    { "KERNEL32.dll", "SetCurrentDirectoryA", stronghold_win32_hle_set_current_directory_a },
    { "KERNEL32.dll", "GetStartupInfoA", stronghold_win32_hle_get_startup_info_a },
    { "KERNEL32.dll", "GetCommandLineA", stronghold_win32_hle_get_command_line_a },
    { "KERNEL32.dll", "CreateDirectoryA", stronghold_win32_hle_create_directory_a },
    { "KERNEL32.dll", "CreateFileA", stronghold_win32_hle_create_file_a },
    { "KERNEL32.dll", "ReadFile", stronghold_win32_hle_read_file },
    { "KERNEL32.dll", "WriteFile", stronghold_win32_hle_write_file },
    { "KERNEL32.dll", "WriteConsoleA", stronghold_win32_hle_write_console_a },
    { "KERNEL32.dll", "SetFilePointer", stronghold_win32_hle_set_file_pointer },
    { "KERNEL32.dll", "SetEndOfFile", stronghold_win32_hle_set_end_of_file },
    { "KERNEL32.dll", "FlushFileBuffers", stronghold_win32_hle_flush_file_buffers },
    { "KERNEL32.dll", "GetFileType", stronghold_win32_hle_get_file_type },
    { "GDI32.dll", "GetDeviceCaps", stronghold_gdi32_hle_get_device_caps },
    { "DDRAW.dll", "DirectDrawCreate", stronghold_ddraw_hle_direct_draw_create },
    { "KERNEL32.dll", "GetLocaleInfoA", stronghold_win32_hle_get_locale_info_a },
    { "KERNEL32.dll", "IsValidLocale", stronghold_win32_hle_is_valid_locale },
    { "KERNEL32.dll", "CompareStringA", stronghold_win32_hle_compare_string_a },
    { "KERNEL32.dll", "GetStringTypeA", stronghold_win32_hle_get_string_type_a },
    { "KERNEL32.dll", "LCMapStringA", stronghold_win32_hle_lcmap_string_a },
    { "KERNEL32.dll", "FileTimeToDosDateTime", stronghold_win32_hle_file_time_to_dos_date_time },
    { "KERNEL32.dll", "EnumSystemLocalesA", stronghold_win32_hle_enum_system_locales_a },
    { "KERNEL32.dll", "TerminateProcess", stronghold_win32_hle_terminate_process },

    { "KERNEL32.dll", "FindFirstFileA", stronghold_win32_hle_find_first_file_a },
    { "KERNEL32.dll", "FindNextFileA", stronghold_win32_hle_find_next_file_a },
    { "KERNEL32.dll", "FindClose", stronghold_win32_hle_find_close },
    { "KERNEL32.dll", "LoadLibraryA", stronghold_win32_hle_load_library_a },
    { "KERNEL32.dll", "FreeLibrary", stronghold_win32_hle_free_library },
    { "ole32.dll", "CoInitialize", stronghold_win32_hle_co_initialize },
    { "ole32.dll", "CoCreateInstance", stronghold_win32_hle_co_create_instance },
    { "mss32.dll", "_AIL_close_stream@4", stronghold_mss32_hle_close_stream },
    { "mss32.dll", "_AIL_set_redist_directory@4", stronghold_mss32_hle_set_redist_directory },
    { "mss32.dll", "_AIL_startup@0", stronghold_mss32_hle_startup },
    { "mss32.dll", "_AIL_waveOutOpen@16", stronghold_mss32_hle_wave_out_open },
    { "mss32.dll", "_AIL_allocate_sample_handle@4", stronghold_mss32_hle_allocate_sample_handle },
    { "mss32.dll", "_AIL_minimum_sample_buffer_size@12", stronghold_mss32_hle_minimum_sample_buffer_size },
    { "mss32.dll", "_AIL_mem_alloc_lock@4", stronghold_mss32_hle_mem_alloc_lock },
    { "mss32.dll", "_AIL_init_sample@4", stronghold_mss32_hle_init_sample },
    { "mss32.dll", "_AIL_set_sample_type@12", stronghold_mss32_hle_set_sample_type },
    { "mss32.dll", "_AIL_stream_status@4", stronghold_mss32_hle_stream_status },
    { "mss32.dll", "_AIL_set_sample_playback_rate@8", stronghold_mss32_hle_set_sample_playback_rate },
    { "mss32.dll", "_AIL_open_stream@12", stronghold_mss32_hle_open_stream },
    { "mss32.dll", "_AIL_set_stream_loop_count@8", stronghold_mss32_hle_set_stream_loop_count },
    { "mss32.dll", "_AIL_start_stream@4", stronghold_mss32_hle_start_stream },
    { "mss32.dll", "_AIL_sample_buffer_ready@4", stronghold_mss32_hle_sample_buffer_ready },
    { "mss32.dll", "_AIL_load_sample_buffer@16", stronghold_mss32_hle_load_sample_buffer },
    { "mss32.dll", "_AIL_release_sample_handle@4", stronghold_mss32_hle_release_sample_handle },
    { "mss32.dll", "_AIL_mem_free_lock@4", stronghold_mss32_hle_mem_free_lock },
    { "mss32.dll", "_AIL_close_digital_driver@4", stronghold_mss32_hle_close_digital_driver },
    { "mss32.dll", "_AIL_shutdown@0", stronghold_mss32_hle_shutdown },
    { "mss32.dll", "_AIL_resume_sample@4", stronghold_mss32_hle_resume_sample },
    { "mss32.dll", "_AIL_pause_stream@8", stronghold_mss32_hle_pause_stream },
    { "mss32.dll", "_AIL_stop_sample@4", stronghold_mss32_hle_stop_sample },
    { "mss32.dll", "_AIL_set_named_sample_file@20", stronghold_mss32_hle_set_named_sample_file },
    { "mss32.dll", "_AIL_start_sample@4", stronghold_mss32_hle_start_sample },
    { "mss32.dll", "_AIL_set_sample_pan@8", stronghold_mss32_hle_set_sample_pan },
    { "mss32.dll", "_AIL_set_sample_loop_count@8", stronghold_mss32_hle_set_sample_loop_count },
    { "mss32.dll", "_AIL_file_read@8", stronghold_mss32_hle_file_read },
    { "mss32.dll", "_AIL_file_size@4", stronghold_mss32_hle_file_size },
    { "mss32.dll", "_AIL_set_sample_volume@8", stronghold_mss32_hle_set_sample_volume },
    { "mss32.dll", "_AIL_set_stream_volume@8", stronghold_mss32_hle_set_stream_volume },
    { "mss32.dll", "_AIL_sample_status@4", stronghold_mss32_hle_sample_status },
    { "mss32.dll", "_AIL_end_sample@4", stronghold_mss32_hle_end_sample },
    { "mss32.dll", "_AIL_set_sample_adpcm_block_size@8", stronghold_mss32_hle_set_sample_adpcm_block_size },
    { "binkw32.dll", "_BinkOpenMiles@4", stronghold_bink_hle_open_miles },
    { "binkw32.dll", "_BinkSetSoundSystem@8", stronghold_bink_hle_set_sound_system },
    { "binkw32.dll", "_BinkClose@4", stronghold_bink_hle_close },
    { "binkw32.dll", "_BinkOpen@8", stronghold_bink_hle_open },
    { "binkw32.dll", "_BinkSetVolume@12", stronghold_bink_hle_set_volume },
    { "binkw32.dll", "_BinkDoFrame@4", stronghold_bink_hle_do_frame },
    { "binkw32.dll", "_BinkPause@8", stronghold_bink_hle_pause },
    { "binkw32.dll", "_BinkDDSurfaceType@4", stronghold_bink_hle_dd_surface_type },
    { "binkw32.dll", "_BinkCopyToBuffer@28", stronghold_bink_hle_copy_to_buffer },
    { "binkw32.dll", "_BinkNextFrame@4", stronghold_bink_hle_next_frame },
    { "binkw32.dll", "_BinkWait@4", stronghold_bink_hle_wait },
    { "comdlg32.dll", "GetOpenFileNameA", stronghold_comdlg_hle_get_open_file_name_a },
    { "comdlg32.dll", "GetSaveFileNameA", stronghold_comdlg_hle_get_save_file_name_a },
    { "ADVAPI32.dll", "RegOpenKeyExA", stronghold_advapi_hle_reg_open_key_ex_a },
    { "ADVAPI32.dll", "RegQueryValueExA", stronghold_advapi_hle_reg_query_value_ex_a },
    { "ADVAPI32.dll", "RegCloseKey", stronghold_advapi_hle_reg_close_key },
    { "SHELL32.dll", "ShellExecuteA", stronghold_shell_hle_execute_a },
    { "ole32.dll", "CoUninitialize", stronghold_ole_hle_co_uninitialize },
    { "SHFOLDER.dll", "SHGetFolderPathA", stronghold_shfolder_hle_get_path_a },

    /* Exact PE named imports. These offline adapters also serve ordinal aliases. */
    { "WSOCK32.dll", "gethostbyname", stronghold_win32_hle_gethostbyname },
    { "WSOCK32.dll", "gethostname", stronghold_win32_hle_gethostname },
    { "WSOCK32.dll", "WSAStartup", stronghold_win32_hle_wsa_startup },
    { "WSOCK32.dll", "WSACleanup", stronghold_win32_hle_wsa_cleanup },
    { "KERNEL32.dll", "RaiseException", stronghold_win32_hle_raise_exception },
    { "KERNEL32.dll", "RtlUnwind", stronghold_win32_hle_rtl_unwind },
    { "KERNEL32.dll", "GetProcAddress", stronghold_win32_hle_get_proc_address },
};

typedef struct {
    const char *module;
    uint16_t ordinal;
    StrongholdRecompFunction function;
} StrongholdWin32HleOrdinalExport;

static const StrongholdWin32HleOrdinalExport ordinal_exports[] = {
    { "WSOCK32.dll", 52u, stronghold_win32_hle_gethostbyname },
    { "WSOCK32.dll", 57u, stronghold_win32_hle_gethostname },
    { "WSOCK32.dll", 115u, stronghold_win32_hle_wsa_startup },
    { "WSOCK32.dll", 116u, stronghold_win32_hle_wsa_cleanup },
    { "DPLAYX.dll", 1u, stronghold_win32_hle_direct_play_create },
};

_Static_assert(
    sizeof(exports) / sizeof(exports[0]) ==
        STRONGHOLD_WIN32_HLE_NAMED_EXPORTS,
    "named HLE export count mismatch");
_Static_assert(
    sizeof(ordinal_exports) / sizeof(ordinal_exports[0]) ==
        STRONGHOLD_WIN32_HLE_ORDINAL_EXPORTS,
    "ordinal HLE export count mismatch");

size_t stronghold_win32_hle_implemented_export_count(void)
{
    return (sizeof(exports) / sizeof(exports[0])) +
           (sizeof(ordinal_exports) / sizeof(ordinal_exports[0]));
}

StrongholdWin32HleRegistryResult stronghold_win32_hle_register_implemented(
    StrongholdWin32ImportTable *imports,
    StrongholdRecompDispatch *dispatch,
    uint32_t guest_stub_base,
    uint32_t guest_stub_stride,
    size_t *registered_count)
{
    const size_t named_export_count = sizeof(exports) / sizeof(exports[0]);
    const size_t ordinal_export_count =
        sizeof(ordinal_exports) / sizeof(ordinal_exports[0]);
    const size_t export_count = named_export_count + ordinal_export_count;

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

    for (size_t i = 0u; i < named_export_count; ++i) {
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
    for (size_t i = 0u; i < ordinal_export_count; ++i) {
        const uint32_t stub_va = guest_stub_base +
            (uint32_t)((named_export_count + i) * guest_stub_stride);
        if (stronghold_win32_import_bind_ordinal(
                imports, ordinal_exports[i].module,
                ordinal_exports[i].ordinal, stub_va) !=
                STRONGHOLD_WIN32_IMPORT_OK)
            return STRONGHOLD_WIN32_HLE_REGISTRY_BIND_FAILED;
        if (stronghold_recomp_bind(
                dispatch, stub_va, ordinal_exports[i].function) !=
                STRONGHOLD_RECOMP_DISPATCH_OK)
            return STRONGHOLD_WIN32_HLE_REGISTRY_BIND_FAILED;
    }

    if (registered_count != NULL)
        *registered_count = export_count;
    return STRONGHOLD_WIN32_HLE_REGISTRY_OK;
}
