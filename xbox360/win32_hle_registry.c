#include "win32_hle_registry.h"

#include "win32_hle.h"

typedef struct {
    const char *name;
    StrongholdRecompFunction function;
} StrongholdWin32HleExport;

static const StrongholdWin32HleExport exports[] = {
    { "GetLastError", stronghold_win32_hle_get_last_error },
    { "SetLastError", stronghold_win32_hle_set_last_error },
    { "GetProcessHeap", stronghold_win32_hle_get_process_heap },
    { "HeapCreate", stronghold_win32_hle_heap_create },
    { "HeapDestroy", stronghold_win32_hle_heap_destroy },
    { "TlsAlloc", stronghold_win32_hle_tls_alloc },
    { "TlsFree", stronghold_win32_hle_tls_free },
    { "TlsGetValue", stronghold_win32_hle_tls_get_value },
    { "TlsSetValue", stronghold_win32_hle_tls_set_value },
    { "GetCurrentThreadId", stronghold_win32_hle_get_current_thread_id },
    { "GetCurrentProcessId", stronghold_win32_hle_get_current_process_id },
    { "InterlockedIncrement", stronghold_win32_hle_interlocked_increment },
    { "InterlockedDecrement", stronghold_win32_hle_interlocked_decrement },
    { "InterlockedExchange", stronghold_win32_hle_interlocked_exchange },
    { "InitializeCriticalSection", stronghold_win32_hle_initialize_critical_section },
    { "DeleteCriticalSection", stronghold_win32_hle_delete_critical_section },
    { "EnterCriticalSection", stronghold_win32_hle_enter_critical_section },
    { "LeaveCriticalSection", stronghold_win32_hle_leave_critical_section },
    { "HeapAlloc", stronghold_win32_hle_heap_alloc },
    { "HeapFree", stronghold_win32_hle_heap_free },
    { "HeapReAlloc", stronghold_win32_hle_heap_realloc },
    { "HeapSize", stronghold_win32_hle_heap_size },
    { "VirtualAlloc", stronghold_win32_hle_virtual_alloc },
    { "VirtualFree", stronghold_win32_hle_virtual_free }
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
                imports, "KERNEL32.dll", exports[i].name, stub_va) !=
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
