#include "win32_hle_runtime.h"

#include "monotonic_clock.h"

#include <string.h>

StrongholdWin32HleRuntimeResult stronghold_win32_hle_runtime_init(
    StrongholdWin32HleRuntime *runtime,
    StrongholdGuestMemory *memory,
    uint32_t guest_stub_base,
    uint32_t guest_stub_stride)
{
    size_t registered = 0u;
    if (runtime == NULL || memory == NULL || memory->bytes == NULL ||
        guest_stub_base == 0u || guest_stub_stride < 4u ||
        (uint64_t)guest_stub_base +
            (uint64_t)(STRONGHOLD_WIN32_HLE_RUNTIME_EXPORTS - 1u) *
                guest_stub_stride > UINT32_MAX)
        return STRONGHOLD_WIN32_HLE_RUNTIME_INVALID;

    memset(runtime, 0, sizeof(*runtime));
    if (!stronghold_win32_hle_context_init(&runtime->context, memory) ||
        !stronghold_win32_import_table_init(
            &runtime->imports, runtime->import_storage,
            STRONGHOLD_WIN32_HLE_RUNTIME_EXPORTS) ||
        stronghold_recomp_dispatch_init(
            &runtime->dispatch, runtime->dispatch_storage,
            STRONGHOLD_WIN32_HLE_RUNTIME_EXPORTS) == 0)
        return STRONGHOLD_WIN32_HLE_RUNTIME_INVALID;

    if (stronghold_win32_hle_register_implemented(
            &runtime->imports, &runtime->dispatch,
            guest_stub_base, guest_stub_stride, &registered) !=
            STRONGHOLD_WIN32_HLE_REGISTRY_OK ||
        registered != STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS)
        return STRONGHOLD_WIN32_HLE_RUNTIME_REGISTRY_ERROR;

    const uint32_t clock_base = guest_stub_base +
        (uint32_t)(STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS *
                   guest_stub_stride);
    const StrongholdClockHleStubAddresses clock_stubs = {
        .get_tick_count = clock_base,
        .query_performance_counter = clock_base + guest_stub_stride,
        .query_performance_frequency = clock_base + 2u * guest_stub_stride,
        .time_get_time = clock_base + 3u * guest_stub_stride,
        .time_begin_period = clock_base + 4u * guest_stub_stride,
        .time_end_period = clock_base + 5u * guest_stub_stride,
        .time_get_dev_caps = clock_base + 6u * guest_stub_stride,
        .time_set_event = clock_base + 7u * guest_stub_stride,
        .time_kill_event = clock_base + 8u * guest_stub_stride
    };
    if (stronghold_clock_hle_bind_imports(
            &runtime->imports, &runtime->dispatch, &clock_stubs, NULL) !=
            STRONGHOLD_CLOCK_HLE_BIND_OK)
        return STRONGHOLD_WIN32_HLE_RUNTIME_REGISTRY_ERROR;

    runtime->initialized = true;
    return STRONGHOLD_WIN32_HLE_RUNTIME_OK;
}

StrongholdWin32ImportResult stronghold_win32_hle_runtime_bind_image(
    StrongholdWin32HleRuntime *runtime,
    const StrongholdPe32Image *image,
    size_t *unresolved_index)
{
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL || image == NULL)
        return STRONGHOLD_WIN32_IMPORT_INVALID;

    return stronghold_pe32_bind_image_imports(
        runtime->context.memory, image, &runtime->imports, unresolved_index);
}

StrongholdWin32ImportResult stronghold_win32_hle_runtime_bind_imports(
    StrongholdWin32HleRuntime *runtime,
    const StrongholdPe32Import *imports,
    size_t import_count,
    size_t *unresolved_index)
{
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL)
        return STRONGHOLD_WIN32_IMPORT_INVALID;

    return stronghold_win32_bind_pe_imports(
        runtime->context.memory, imports, import_count,
        &runtime->imports, unresolved_index);
}

bool stronghold_win32_hle_runtime_attach_cpu(
    StrongholdWin32HleRuntime *runtime,
    StrongholdX86CpuState *cpu)
{
    if (runtime == NULL || cpu == NULL || !runtime->initialized ||
        runtime->context.memory == NULL)
        return false;

    if (!stronghold_x86_cpu_bind_runtime(
            cpu, runtime->context.memory, &runtime->dispatch))
        return false;
    cpu->host_context = &runtime->context;
    runtime->timer_dispatcher.source_cpu = cpu;
    runtime->timer_dispatcher.dispatch = &runtime->dispatch;
    stronghold_win32_hle_set_clock(
        &runtime->context, stronghold_clock_hle_platform_monotonic_read,
        NULL, stronghold_clock_hle_guest_dispatch_timer,
        &runtime->timer_dispatcher);
    if (cpu->thread_id == 0u)
        cpu->thread_id = 1u;
    return true;
}
