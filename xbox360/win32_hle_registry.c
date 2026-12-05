#include "win32_hle_registry.h"

#include "clock_hle.h"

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
    { "WINMM.dll", "timeGetDevCaps", stronghold_clock_hle_time_get_dev_caps },
    { "WINMM.dll", "timeBeginPeriod", stronghold_clock_hle_time_begin_period },
    { "WINMM.dll", "timeSetEvent", stronghold_clock_hle_time_set_event },
    { "WINMM.dll", "timeKillEvent", stronghold_clock_hle_time_kill_event },
    { "WINMM.dll", "timeEndPeriod", stronghold_clock_hle_time_end_period },
    { "WINMM.dll", "timeGetTime", stronghold_clock_hle_time_get_time },
    { "KERNEL32.dll", "GetTickCount", stronghold_clock_hle_get_tick_count },
    { "KERNEL32.dll", "QueryPerformanceCounter",
      stronghold_clock_hle_query_performance_counter },
    { "KERNEL32.dll", "QueryPerformanceFrequency",
      stronghold_clock_hle_query_performance_frequency }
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
