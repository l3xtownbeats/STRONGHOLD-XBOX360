#include "win32_hle_runtime.h"

#include "win32_hle_registry.h"

#include "monotonic_clock.h"

#include <stdlib.h>
#include <string.h>

bool stronghold_win32_hle_runtime_attach_process_heap(
    StrongholdWin32HleRuntime *runtime)
{
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL)
        return false;
    if (runtime->process_heap_initialized)
        return true;

    const uint64_t heap_end =
        (uint64_t)STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_BASE +
        (uint64_t)STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_SIZE;
    const uint64_t memory_end =
        (uint64_t)runtime->context.memory->guest_base +
        (uint64_t)runtime->context.memory->size;
    if (heap_end > UINT32_MAX + UINT64_C(1) ||
        STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_BASE <
            runtime->context.memory->guest_base ||
        heap_end > memory_end)
        return false;

    if (!stronghold_guest_heap_init(
            &runtime->process_heap,
            runtime->context.memory,
            STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_BASE,
            STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_SIZE,
            runtime->process_heap_blocks,
            STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_BLOCKS))
        return false;

    if (!stronghold_win32_hle_attach_process_heap(
            &runtime->context,
            &runtime->process_heap,
            STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_HANDLE))
        return false;

    runtime->process_heap_initialized = true;
    return true;
}

StrongholdWin32HleRuntimeResult stronghold_win32_hle_runtime_init(
    StrongholdWin32HleRuntime *runtime,
    StrongholdGuestMemory *memory,
    uint32_t guest_stub_base,
    uint32_t guest_stub_stride)
{
    size_t registered = 0u;
    if (runtime == NULL || memory == NULL || memory->bytes == NULL ||
        guest_stub_base == 0u || guest_stub_stride < 4u)
        return STRONGHOLD_WIN32_HLE_RUNTIME_INVALID;

    const size_t implemented_exports =
        stronghold_win32_hle_implemented_export_count();
    if (implemented_exports == 0u ||
        (uint64_t)guest_stub_base +
            (uint64_t)(implemented_exports - 1u) *
                guest_stub_stride > UINT32_MAX)
        return STRONGHOLD_WIN32_HLE_RUNTIME_INVALID;

    memset(runtime, 0, sizeof(*runtime));
    if (!stronghold_win32_hle_context_init(&runtime->context, memory) ||
        !stronghold_win32_import_table_init(
            &runtime->imports, runtime->import_storage,
            STRONGHOLD_WIN32_HLE_RUNTIME_MAX_IMPORT_BINDINGS) ||
        stronghold_recomp_dispatch_init(
            &runtime->dispatch, runtime->dispatch_storage,
            STRONGHOLD_WIN32_HLE_RUNTIME_MAX_DISPATCH_ENTRIES) == 0)
        return STRONGHOLD_WIN32_HLE_RUNTIME_INVALID;

    if (stronghold_win32_hle_register_implemented(
            &runtime->imports, &runtime->dispatch,
            guest_stub_base, guest_stub_stride, &registered) !=
            STRONGHOLD_WIN32_HLE_REGISTRY_OK ||
        registered != implemented_exports)
        return STRONGHOLD_WIN32_HLE_RUNTIME_REGISTRY_ERROR;

    const uint32_t clock_base = guest_stub_base +
        (uint32_t)(registered * guest_stub_stride);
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


StrongholdPe32LoadResult stronghold_win32_hle_runtime_load_image(
    StrongholdWin32HleRuntime *runtime,
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGuestAddressSpace *address_space,
    StrongholdPe32Image *image,
    size_t *unresolved_index)
{
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL || address_space == NULL ||
        image == NULL || file_data == NULL)
        return STRONGHOLD_PE32_LOAD_INVALID;

    const StrongholdPe32LoadResult result = stronghold_pe32_load_image(
        file_data, file_size, runtime->context.memory, address_space,
        &runtime->imports, image, unresolved_index);
    if ((result == STRONGHOLD_PE32_LOAD_READY ||
         result == STRONGHOLD_PE32_LOAD_IMPORTS_FAILED) &&
        image->machine == STRONGHOLD_PE32_MACHINE_I386 &&
        image->image_base != 0u)
        (void)stronghold_win32_hle_set_main_module(
            &runtime->context, image->image_base, "Stronghold.exe");
    return result;
}

StrongholdWin32ImportResult stronghold_win32_hle_runtime_audit_image_imports(
    StrongholdWin32HleRuntime *runtime,
    const StrongholdPe32Image *image,
    StrongholdPe32Import *unresolved_imports,
    size_t unresolved_capacity,
    size_t *unresolved_count)
{
    if (unresolved_count != NULL)
        *unresolved_count = 0u;
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL || image == NULL ||
        unresolved_count == NULL ||
        (unresolved_capacity != 0u && unresolved_imports == NULL))
        return STRONGHOLD_WIN32_IMPORT_INVALID;

    size_t import_count = 0u;
    if (!stronghold_pe32_collect_imports(
            runtime->context.memory, image, NULL, 0u, &import_count))
        return STRONGHOLD_WIN32_IMPORT_INVALID;
    if (import_count > STRONGHOLD_PE32_MAX_IMPORTS)
        return STRONGHOLD_WIN32_IMPORT_FULL;
    if (import_count == 0u)
        return STRONGHOLD_WIN32_IMPORT_OK;

    StrongholdPe32Import *const imports =
        (StrongholdPe32Import *)calloc(import_count, sizeof(*imports));
    if (imports == NULL)
        return STRONGHOLD_WIN32_IMPORT_MEMORY_ERROR;

    size_t collected = 0u;
    if (!stronghold_pe32_collect_imports(
            runtime->context.memory, image, imports,
            import_count, &collected) || collected != import_count) {
        free(imports);
        return STRONGHOLD_WIN32_IMPORT_INVALID;
    }

    const StrongholdWin32ImportResult result =
        stronghold_win32_audit_pe_imports(
            imports, import_count, &runtime->imports,
            unresolved_imports, unresolved_capacity, unresolved_count);
    free(imports);
    return result;
}

StrongholdWin32ImportResult stronghold_win32_hle_runtime_bind_image(
    StrongholdWin32HleRuntime *runtime,
    const StrongholdPe32Image *image,
    size_t *unresolved_index)
{
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL || image == NULL)
        return STRONGHOLD_WIN32_IMPORT_INVALID;

    const StrongholdWin32ImportResult result =
        stronghold_pe32_bind_image_imports(
            runtime->context.memory, image, &runtime->imports,
            unresolved_index);
    if ((result == STRONGHOLD_WIN32_IMPORT_OK ||
         result == STRONGHOLD_WIN32_IMPORT_UNRESOLVED ||
         result == STRONGHOLD_WIN32_IMPORT_FULL) &&
        image->machine == STRONGHOLD_PE32_MACHINE_I386 &&
        image->image_base == runtime->context.memory->guest_base)
        (void)stronghold_win32_hle_set_main_module(
            &runtime->context, image->image_base, "Stronghold.exe");
    return result;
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


StrongholdRecompDispatchResult stronghold_win32_hle_runtime_register_guest_function(
    StrongholdWin32HleRuntime *runtime,
    uint32_t guest_va,
    StrongholdRecompFunction function)
{
    if (runtime == NULL || !runtime->initialized ||
        guest_va == 0u || function == NULL)
        return STRONGHOLD_RECOMP_DISPATCH_INVALID;
    return stronghold_recomp_bind(&runtime->dispatch, guest_va, function);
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
    runtime->context.dispatch = &runtime->dispatch;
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

bool stronghold_win32_hle_runtime_pump_timers(
    StrongholdWin32HleRuntime *runtime,
    size_t *callbacks_dispatched)
{
    if (callbacks_dispatched != NULL)
        *callbacks_dispatched = 0u;
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL ||
        runtime->context.clock_read == NULL ||
        runtime->context.invoke_guest_timer == NULL)
        return false;

    uint32_t dispatched = 0u;
    if (!stronghold_clock_hle_pump(
            &runtime->context, &dispatched))
        return false;
    if (callbacks_dispatched != NULL)
        *callbacks_dispatched = (size_t)dispatched;
    return true;
}
