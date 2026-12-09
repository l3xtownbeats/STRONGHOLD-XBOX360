#include "win32_hle_registry.h"

#include "win32_hle.h"
#include "clock_hle.h"

#include <string.h>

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
    { "KERNEL32.dll", "GetCPInfo", stronghold_win32_hle_get_cp_info },
    { "KERNEL32.dll", "IsValidCodePage", stronghold_win32_hle_is_valid_code_page },
    { "KERNEL32.dll", "WideCharToMultiByte", stronghold_win32_hle_wide_char_to_multi_byte },
    { "KERNEL32.dll", "GetEnvironmentStringsW", stronghold_win32_hle_get_environment_strings_w },
    { "KERNEL32.dll", "FreeEnvironmentStringsW", stronghold_win32_hle_free_environment_strings_w },
    { "KERNEL32.dll", "GetLocaleInfoW", stronghold_win32_hle_get_locale_info_w },
    { "KERNEL32.dll", "LCMapStringW", stronghold_win32_hle_lcmap_string_w },
    { "KERNEL32.dll", "GetStringTypeW", stronghold_win32_hle_get_string_type_w },
    { "KERNEL32.dll", "CompareStringW", stronghold_win32_hle_compare_string_w },
    { "KERNEL32.dll", "CreateFileW", stronghold_win32_hle_create_file_w },
    { "KERNEL32.dll", "WriteConsoleW", stronghold_win32_hle_write_console_w },
    { "KERNEL32.dll", "GetProcAddress", stronghold_win32_hle_get_proc_address },
    { "KERNEL32.dll", "RaiseException", stronghold_win32_hle_raise_exception },
    { "KERNEL32.dll", "RtlUnwind", stronghold_win32_hle_rtl_unwind },
    /* Append-only: preserve all existing named-import stub indices. */
    { "KERNEL32.dll", "EncodePointer", stronghold_win32_hle_encode_pointer },
    { "KERNEL32.dll", "DecodePointer", stronghold_win32_hle_decode_pointer },
    { "KERNEL32.dll", "InitializeCriticalSectionAndSpinCount", stronghold_win32_hle_initialize_critical_section_and_spin_count },
    /* Append-only: preserve all existing guest import-stub addresses. */
    { "KERNEL32.dll", "FlsAlloc", stronghold_win32_hle_fls_alloc },
    { "KERNEL32.dll", "FlsFree", stronghold_win32_hle_fls_free },
    { "KERNEL32.dll", "FlsGetValue", stronghold_win32_hle_fls_get_value },
    { "KERNEL32.dll", "FlsSetValue", stronghold_win32_hle_fls_set_value },
    /* Append-only: the guest CRT resolves this API dynamically by name. */
    { "KERNEL32.dll", "IsProcessorFeaturePresent", stronghold_win32_hle_is_processor_feature_present },
};

static const StrongholdWin32HleExport clock_exports[] = {
    { "KERNEL32.dll", "GetTickCount", stronghold_clock_hle_get_tick_count },
    { "KERNEL32.dll", "QueryPerformanceCounter", stronghold_clock_hle_query_performance_counter },
    { "KERNEL32.dll", "QueryPerformanceFrequency", stronghold_clock_hle_query_performance_frequency },
    { "WINMM.dll", "timeGetTime", stronghold_clock_hle_time_get_time },
    { "WINMM.dll", "timeBeginPeriod", stronghold_clock_hle_time_begin_period },
    { "WINMM.dll", "timeEndPeriod", stronghold_clock_hle_time_end_period },
    { "WINMM.dll", "timeGetDevCaps", stronghold_clock_hle_time_get_dev_caps },
    { "WINMM.dll", "timeSetEvent", stronghold_clock_hle_time_set_event },
    { "WINMM.dll", "timeKillEvent", stronghold_clock_hle_time_kill_event },
    { "NTDLL.dll", "LdrUnloadDll", stronghold_win32_hle_ldr_unload_dll }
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


static bool registry_ascii_equal_ci(const char *left, const char *right)
{
    if (left == NULL || right == NULL)
        return false;
    while (*left != '\0' && *right != '\0') {
        char a = *left;
        char b = *right;
        if (a >= 'A' && a <= 'Z') a = (char)(a + ('a' - 'A'));
        if (b >= 'A' && b <= 'Z') b = (char)(b + ('a' - 'A'));
        if (a != b) return false;
        ++left;
        ++right;
    }
    return *left == '\0' && *right == '\0';
}

static bool synthetic_write_u16(StrongholdGuestMemory *memory,
    uint32_t base, uint32_t offset, uint16_t value)
{
    const uint64_t address = (uint64_t)base + offset;
    return address <= UINT32_MAX &&
        stronghold_guest_write16(memory, (uint32_t)address, value);
}

static bool synthetic_write_u32(StrongholdGuestMemory *memory,
    uint32_t base, uint32_t offset, uint32_t value)
{
    const uint64_t address = (uint64_t)base + offset;
    return address <= UINT32_MAX &&
        stronghold_guest_write32(memory, (uint32_t)address, value);
}

static bool synthetic_write_string(StrongholdGuestMemory *memory,
    uint32_t base, uint32_t rva, const char *value)
{
    const size_t length = value != NULL ? strlen(value) : 0u;
    const uint64_t address = (uint64_t)base + rva;
    return length != 0u && address <= UINT32_MAX &&
        length < STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE - rva &&
        stronghold_guest_write_bytes(
            memory, (uint32_t)address, value, length + 1u);
}

StrongholdWin32HleRegistryResult stronghold_win32_hle_build_synthetic_module(
    StrongholdGuestMemory *memory,
    StrongholdRecompDispatch *dispatch,
    const char *module_name,
    uint32_t guest_image_base,
    StrongholdPe32Image *image)
{
    const StrongholdWin32HleExport *ordered[STRONGHOLD_WIN32_HLE_SYNTHETIC_MAX_EXPORTS];
    size_t export_count = 0u;
    uint32_t function_rvas[STRONGHOLD_WIN32_HLE_SYNTHETIC_MAX_EXPORTS];
    uint32_t name_rvas[STRONGHOLD_WIN32_HLE_SYNTHETIC_MAX_EXPORTS];
    uint16_t name_ordinals[STRONGHOLD_WIN32_HLE_SYNTHETIC_MAX_EXPORTS];
    const uint32_t image_size = STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE;
    const uint32_t export_rva = STRONGHOLD_WIN32_HLE_SYNTHETIC_EXPORT_RVA;
    const uint32_t stub_rva = STRONGHOLD_WIN32_HLE_SYNTHETIC_STUB_RVA;
    const uint32_t stub_stride = STRONGHOLD_WIN32_HLE_SYNTHETIC_STUB_STRIDE;

    if (memory == NULL || memory->bytes == NULL || dispatch == NULL ||
        module_name == NULL || image == NULL || guest_image_base == 0u ||
        (guest_image_base & 0xFFFFu) != 0u ||
        !stronghold_guest_memory_contains(memory, guest_image_base, image_size) ||
        dispatch->count > dispatch->capacity ||
        (dispatch->capacity != 0u && dispatch->entries == NULL))
        return STRONGHOLD_WIN32_HLE_REGISTRY_INVALID;

    const size_t module_name_length = strlen(module_name);
    if (module_name_length == 0u ||
        module_name_length >= STRONGHOLD_PE32_MODULE_NAME_BYTES)
        return STRONGHOLD_WIN32_HLE_REGISTRY_INVALID;

    for (size_t i = 0u; i < sizeof(exports) / sizeof(exports[0]); ++i) {
        if (!registry_ascii_equal_ci(exports[i].module, module_name))
            continue;
        if (exports[i].name == NULL || exports[i].function == NULL ||
            export_count >= STRONGHOLD_WIN32_HLE_SYNTHETIC_MAX_EXPORTS)
            return STRONGHOLD_WIN32_HLE_REGISTRY_INVALID;
        ordered[export_count++] = &exports[i];
    }
    for (size_t i = 0u; i < sizeof(clock_exports) / sizeof(clock_exports[0]); ++i) {
        if (!registry_ascii_equal_ci(clock_exports[i].module, module_name))
            continue;
        if (clock_exports[i].name == NULL || clock_exports[i].function == NULL ||
            export_count >= STRONGHOLD_WIN32_HLE_SYNTHETIC_MAX_EXPORTS)
            return STRONGHOLD_WIN32_HLE_REGISTRY_INVALID;
        ordered[export_count++] = &clock_exports[i];
    }
    if (export_count == 0u ||
        export_count > dispatch->capacity - dispatch->count)
        return export_count == 0u
            ? STRONGHOLD_WIN32_HLE_REGISTRY_INVALID
            : STRONGHOLD_WIN32_HLE_REGISTRY_CAPACITY;

    for (size_t i = 1u; i < export_count; ++i) {
        const StrongholdWin32HleExport *item = ordered[i];
        size_t j = i;
        while (j != 0u && strcmp(ordered[j - 1u]->name, item->name) > 0) {
            ordered[j] = ordered[j - 1u];
            --j;
        }
        ordered[j] = item;
    }
    for (size_t i = 1u; i < export_count; ++i)
        if (strcmp(ordered[i - 1u]->name, ordered[i]->name) == 0)
            return STRONGHOLD_WIN32_HLE_REGISTRY_INVALID;

    const uint32_t functions_rva = export_rva + 0x40u;
    const uint32_t names_rva =
        (functions_rva + (uint32_t)export_count * 4u + 3u) & ~3u;
    const uint32_t ordinals_rva =
        (names_rva + (uint32_t)export_count * 4u + 1u) & ~1u;
    uint32_t cursor =
        (ordinals_rva + (uint32_t)export_count * 2u + 1u) & ~1u;
    const uint32_t module_name_rva = cursor;
    if ((uint64_t)cursor + module_name_length + 1u > stub_rva)
        return STRONGHOLD_WIN32_HLE_REGISTRY_CAPACITY;
    cursor += (uint32_t)module_name_length + 1u;

    for (size_t i = 0u; i < export_count; ++i) {
        const size_t length = strlen(ordered[i]->name);
        if (length == 0u || length >= STRONGHOLD_PE32_SYMBOL_NAME_BYTES ||
            (uint64_t)cursor + length + 1u > stub_rva)
            return STRONGHOLD_WIN32_HLE_REGISTRY_CAPACITY;
        name_rvas[i] = cursor;
        function_rvas[i] = stub_rva + (uint32_t)i * stub_stride;
        name_ordinals[i] = (uint16_t)i;
        cursor += (uint32_t)length + 1u;
    }
    if ((uint64_t)stub_rva + (uint64_t)export_count * stub_stride > image_size ||
        cursor <= export_rva || cursor - export_rva > 0x7000u)
        return STRONGHOLD_WIN32_HLE_REGISTRY_CAPACITY;
    const uint32_t export_size = cursor - export_rva;

    const size_t memory_offset =
        (size_t)((uint64_t)guest_image_base - memory->guest_base);
    memset(memory->bytes + memory_offset, 0, image_size);

    bool written =
        synthetic_write_u16(memory, guest_image_base, 0x00u, 0x5A4Du) &&
        synthetic_write_u32(memory, guest_image_base, 0x3Cu, 0x80u) &&
        synthetic_write_u32(memory, guest_image_base, 0x80u, 0x00004550u) &&
        synthetic_write_u16(memory, guest_image_base, 0x84u, 0x014Cu) &&
        synthetic_write_u16(memory, guest_image_base, 0x86u, 1u) &&
        synthetic_write_u16(memory, guest_image_base, 0x94u, 0x00E0u) &&
        synthetic_write_u16(memory, guest_image_base, 0x96u, 0x2102u) &&
        synthetic_write_u16(memory, guest_image_base, 0x98u, 0x010Bu) &&
        synthetic_write_u32(memory, guest_image_base, 0x9Cu, 0x0000F000u) &&
        synthetic_write_u32(memory, guest_image_base, 0xACu, 0x00001000u) &&
        synthetic_write_u32(memory, guest_image_base, 0xB0u, 0x00001000u) &&
        synthetic_write_u32(memory, guest_image_base, 0xB4u, guest_image_base) &&
        synthetic_write_u32(memory, guest_image_base, 0xB8u, 0x00001000u) &&
        synthetic_write_u32(memory, guest_image_base, 0xBCu, 0x00000200u) &&
        synthetic_write_u32(memory, guest_image_base, 0xD0u, image_size) &&
        synthetic_write_u32(memory, guest_image_base, 0xD4u, 0x00000200u) &&
        synthetic_write_u16(memory, guest_image_base, 0xDCu, 2u) &&
        synthetic_write_u32(memory, guest_image_base, 0xF4u, 16u) &&
        synthetic_write_u32(memory, guest_image_base, 0xF8u, export_rva) &&
        synthetic_write_u32(memory, guest_image_base, 0xFCu, export_size) &&
        stronghold_guest_write_bytes(
            memory, guest_image_base + 0x178u, ".xexp", 5u) &&
        synthetic_write_u32(memory, guest_image_base, 0x180u, 0x0000F000u) &&
        synthetic_write_u32(memory, guest_image_base, 0x184u, 0x00001000u) &&
        synthetic_write_u32(memory, guest_image_base, 0x188u, 0x0000F000u) &&
        synthetic_write_u32(memory, guest_image_base, 0x18Cu, 0x00000200u) &&
        synthetic_write_u32(memory, guest_image_base, 0x19Cu, 0xE0000060u) &&
        synthetic_write_u32(memory, guest_image_base, export_rva + 12u,
                            module_name_rva) &&
        synthetic_write_u32(memory, guest_image_base, export_rva + 16u, 1u) &&
        synthetic_write_u32(memory, guest_image_base, export_rva + 20u,
                            (uint32_t)export_count) &&
        synthetic_write_u32(memory, guest_image_base, export_rva + 24u,
                            (uint32_t)export_count) &&
        synthetic_write_u32(memory, guest_image_base, export_rva + 28u,
                            functions_rva) &&
        synthetic_write_u32(memory, guest_image_base, export_rva + 32u,
                            names_rva) &&
        synthetic_write_u32(memory, guest_image_base, export_rva + 36u,
                            ordinals_rva) &&
        synthetic_write_string(memory, guest_image_base, module_name_rva,
                               module_name);
    for (size_t i = 0u; written && i < export_count; ++i) {
        written =
            synthetic_write_u32(memory, guest_image_base,
                                functions_rva + (uint32_t)i * 4u,
                                function_rvas[i]) &&
            synthetic_write_u32(memory, guest_image_base,
                                names_rva + (uint32_t)i * 4u,
                                name_rvas[i]) &&
            synthetic_write_u16(memory, guest_image_base,
                                ordinals_rva + (uint32_t)i * 2u,
                                name_ordinals[i]) &&
            synthetic_write_string(memory, guest_image_base, name_rvas[i],
                                   ordered[i]->name);
    }
    if (!written) {
        memset(memory->bytes + memory_offset, 0, image_size);
        return STRONGHOLD_WIN32_HLE_REGISTRY_INVALID;
    }

    size_t bound = 0u;
    for (; bound < export_count; ++bound) {
        const uint32_t function_va = guest_image_base + function_rvas[bound];
        const StrongholdRecompDispatchResult result = stronghold_recomp_bind(
            dispatch, function_va, ordered[bound]->function);
        if (result != STRONGHOLD_RECOMP_DISPATCH_OK) {
            while (bound != 0u) {
                --bound;
                (void)stronghold_recomp_unbind(
                    dispatch, guest_image_base + function_rvas[bound]);
            }
            memset(memory->bytes + memory_offset, 0, image_size);
            return result == STRONGHOLD_RECOMP_DISPATCH_FULL
                ? STRONGHOLD_WIN32_HLE_REGISTRY_CAPACITY
                : STRONGHOLD_WIN32_HLE_REGISTRY_BIND_FAILED;
        }
    }

    memset(image, 0, sizeof(*image));
    image->machine = STRONGHOLD_PE32_MACHINE_I386;
    image->section_count = 1u;
    image->optional_header_size = 0x00E0u;
    image->subsystem = 2u;
    image->image_base = guest_image_base;
    image->preferred_image_base = guest_image_base;
    image->section_alignment = 0x1000u;
    image->file_alignment = 0x200u;
    image->size_of_image = image_size;
    image->size_of_headers = 0x200u;
    image->export_directory_rva = export_rva;
    image->export_directory_size = export_size;
    (void)strcpy(image->sections[0].name, ".xexp");
    image->sections[0].virtual_address = 0x1000u;
    image->sections[0].virtual_size = 0xF000u;
    image->sections[0].mapped_size = 0xF000u;
    image->sections[0].raw_offset = 0x200u;
    image->sections[0].raw_size = 0xF000u;
    image->sections[0].characteristics = 0xE0000060u;
    return STRONGHOLD_WIN32_HLE_REGISTRY_OK;
}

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
