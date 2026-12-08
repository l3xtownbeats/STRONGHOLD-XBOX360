#include "pe32_bootstrap.h"
#include "win32_seh.h"
#include "guest_module_registry.h"
#include "pe32_image.h"
#if defined(STRONGHOLD_HAS_GENERATED_STARTUP_SLICE)
#include "stronghold_hd_startup_registry.h"
#endif
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
#include "stronghold_hd_full_closure_registry.h"
#endif

#include <stdlib.h>
#include <string.h>

static bool bootstrap_reserve_runtime_regions(
    StrongholdPe32Bootstrap *bootstrap)
{
    if (!stronghold_guest_address_space_reserve(
            &bootstrap->address_space,
            STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_BASE,
            STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_SIZE,
            STRONGHOLD_GUEST_REGION_HEAP))
        return false;

    if (!stronghold_guest_address_space_reserve(
            &bootstrap->address_space,
            STRONGHOLD_PE32_BOOTSTRAP_STACK_BASE,
            STRONGHOLD_PE32_BOOTSTRAP_STACK_SIZE,
            STRONGHOLD_GUEST_REGION_STACK))
        return false;

    if (!stronghold_guest_address_space_reserve(
            &bootstrap->address_space,
            STRONGHOLD_WIN32_SEH_SCRATCH_BASE,
            STRONGHOLD_WIN32_SEH_SCRATCH_SIZE,
            STRONGHOLD_GUEST_REGION_RUNTIME))
        return false;

    return true;
}

bool stronghold_pe32_bootstrap_init(
    StrongholdPe32Bootstrap *bootstrap)
{
    if (bootstrap == NULL)
        return false;

    memset(bootstrap, 0, sizeof(*bootstrap));
    bootstrap->guest_arena_size =
        STRONGHOLD_PE32_BOOTSTRAP_GUEST_ARENA_SIZE;
    bootstrap->guest_arena = (uint8_t *)calloc(
        bootstrap->guest_arena_size, 1u);
    if (bootstrap->guest_arena == NULL)
        return false;

    if (!stronghold_guest_memory_init(
            &bootstrap->memory,
            bootstrap->guest_arena,
            0u,
            bootstrap->guest_arena_size)) {
        stronghold_pe32_bootstrap_destroy(bootstrap);
        return false;
    }

    stronghold_guest_address_space_init(&bootstrap->address_space);
    if (!bootstrap_reserve_runtime_regions(bootstrap)) {
        stronghold_pe32_bootstrap_destroy(bootstrap);
        return false;
    }

    if (stronghold_win32_hle_runtime_init(
            &bootstrap->runtime,
            &bootstrap->memory,
            STRONGHOLD_PE32_BOOTSTRAP_IMPORT_STUB_BASE,
            STRONGHOLD_PE32_BOOTSTRAP_IMPORT_STUB_STRIDE) !=
            STRONGHOLD_WIN32_HLE_RUNTIME_OK) {
        stronghold_pe32_bootstrap_destroy(bootstrap);
        return false;
    }

    if (!stronghold_win32_hle_runtime_attach_process_heap(
            &bootstrap->runtime)) {
        stronghold_pe32_bootstrap_destroy(bootstrap);
        return false;
    }

    stronghold_win32_hle_set_standard_handles(
        &bootstrap->runtime.context,
        STRONGHOLD_PE32_BOOTSTRAP_STDIN_HANDLE,
        STRONGHOLD_PE32_BOOTSTRAP_STDOUT_HANDLE,
        STRONGHOLD_PE32_BOOTSTRAP_STDERR_HANDLE);
    return true;
}

void stronghold_pe32_bootstrap_destroy(
    StrongholdPe32Bootstrap *bootstrap)
{
    if (bootstrap == NULL)
        return;
    free(bootstrap->guest_arena);
    memset(bootstrap, 0, sizeof(*bootstrap));
}

StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_load(
    StrongholdPe32Bootstrap *bootstrap,
    const uint8_t *pe32_bytes,
    size_t pe32_size)
{
    if (bootstrap == NULL || bootstrap->guest_arena == NULL ||
        pe32_bytes == NULL || pe32_size == 0u)
        return STRONGHOLD_PE32_BOOTSTRAP_INVALID;

    size_t unresolved_index = SIZE_MAX;
    const StrongholdPe32LoadResult load_result =
        stronghold_win32_hle_runtime_load_image(
            &bootstrap->runtime,
            pe32_bytes,
            pe32_size,
            &bootstrap->address_space,
            &bootstrap->image,
            &unresolved_index);

    if (load_result != STRONGHOLD_PE32_LOAD_READY &&
        load_result != STRONGHOLD_PE32_LOAD_IMPORTS_FAILED)
        return STRONGHOLD_PE32_BOOTSTRAP_IMAGE;

    bootstrap->image_loaded = true;

    StrongholdWin32ImportResult audit_result =
        stronghold_win32_hle_runtime_audit_image_imports(
            &bootstrap->runtime,
            &bootstrap->image,
            bootstrap->unresolved_imports,
            STRONGHOLD_PE32_MAX_IMPORTS,
            &bootstrap->unresolved_count);
    if (audit_result != STRONGHOLD_WIN32_IMPORT_OK ||
        bootstrap->unresolved_count != 0u ||
        load_result == STRONGHOLD_PE32_LOAD_IMPORTS_FAILED) {
        bootstrap->imports_resolved = false;
        bootstrap->execution_ready = false;
        return STRONGHOLD_PE32_BOOTSTRAP_IMPORTS_UNRESOLVED;
    }

    bootstrap->imports_resolved = true;
    if (stronghold_win32_hle_runtime_install_builtin_modules(
            &bootstrap->runtime, &bootstrap->address_space) !=
            STRONGHOLD_WIN32_HLE_RUNTIME_OK)
        return STRONGHOLD_PE32_BOOTSTRAP_ADDRESS_SPACE;
    if (!stronghold_win32_hle_runtime_attach_process_heap(
            &bootstrap->runtime))
        return STRONGHOLD_PE32_BOOTSTRAP_MEMORY;
    stronghold_x86_cpu_reset(&bootstrap->cpu);
    if (!stronghold_win32_hle_runtime_attach_cpu(
            &bootstrap->runtime, &bootstrap->cpu))
        return STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE;
    if (!stronghold_win32_hle_runtime_set_stack_bounds(
            &bootstrap->runtime,
            STRONGHOLD_PE32_BOOTSTRAP_STACK_BASE +
                STRONGHOLD_PE32_BOOTSTRAP_STACK_SIZE,
            STRONGHOLD_PE32_BOOTSTRAP_STACK_BASE))
        return STRONGHOLD_PE32_BOOTSTRAP_MEMORY;

    bootstrap->cpu.eip = bootstrap->image.entry_point_va;
    bootstrap->cpu.esp =
        STRONGHOLD_PE32_BOOTSTRAP_STACK_BASE +
        STRONGHOLD_PE32_BOOTSTRAP_STACK_SIZE - 16u;
    bootstrap->cpu.thread_id = 1u;
    bootstrap->cpu_attached = true;
    bootstrap->execution_ready = false;
    bootstrap->full_closure_registered = false;
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
    /*
     * Experimental full-closure builds contain a generated registry for every
     * lifted zero-TODO entry in the verified direct-call closure. Register it
     * before exposing the original PE entrypoint to the stepper.
     */
    if (!stronghold_hd_register_full_closure(&bootstrap->runtime))
        return STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE;
    bootstrap->full_closure_registered = true;
    bootstrap->startup_slice_registered = false;
    bootstrap->execution_ready = true;
#elif defined(STRONGHOLD_HAS_GENERATED_STARTUP_SLICE)
    if (bootstrap->image.entry_point_va == STRONGHOLD_HD_PE_ENTRY_POINT_VA) {
        if (!stronghold_hd_register_startup_slice(&bootstrap->runtime.dispatch))
            return STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE;
        bootstrap->startup_slice_registered = true;
        /* Four entry functions only: execution remains gated until
         * the remaining call closure and import semantics are closed. */
    }
#endif
    return STRONGHOLD_PE32_BOOTSTRAP_OK;
}


StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_seed_kernel32_export(
    StrongholdPe32Bootstrap *bootstrap,
    const char *export_name,
    uint32_t guest_cache_slot_va,
    uint32_t *function_guest_va)
{
    if (function_guest_va != NULL)
        *function_guest_va = 0u;
    if (bootstrap == NULL || !bootstrap->image_loaded ||
        !bootstrap->imports_resolved || !bootstrap->runtime.initialized ||
        bootstrap->runtime.context.memory != &bootstrap->memory ||
        export_name == NULL || export_name[0] == '\0' ||
        guest_cache_slot_va == 0u || function_guest_va == NULL)
        return STRONGHOLD_PE32_BOOTSTRAP_INVALID;

    const StrongholdPe32Image *const kernel32 =
        stronghold_guest_module_find(
            &bootstrap->runtime.module_registry, "kernel32.dll");
    if (kernel32 == NULL)
        return STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE;

    uint32_t resolved_guest_va = 0u;
    const StrongholdPe32ExportResult lookup =
        stronghold_pe32_find_export_by_name(
            &bootstrap->memory, kernel32, export_name, &resolved_guest_va);
    if (lookup != STRONGHOLD_PE32_EXPORT_FOUND || resolved_guest_va == 0u)
        return STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE;

    if (!stronghold_guest_write32(
            &bootstrap->memory, guest_cache_slot_va, resolved_guest_va))
        return STRONGHOLD_PE32_BOOTSTRAP_MEMORY;

    *function_guest_va = resolved_guest_va;
    return STRONGHOLD_PE32_BOOTSTRAP_OK;
}

StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_seed_static_critical_sections(
    StrongholdPe32Bootstrap *bootstrap,
    uint32_t table_guest_va,
    uint32_t pool_guest_va,
    uint32_t entry_count,
    uint32_t table_entry_stride,
    uint64_t expected_enabled_mask,
    uint32_t *seeded_count)
{
    enum {
        CRT_GUEST_CRITICAL_SECTION_BYTES = 24u,
        CRT_STATIC_LOCK_TABLE_MAX_ENTRIES = 64u
    };
    uint32_t pointers[CRT_STATIC_LOCK_TABLE_MAX_ENTRIES];
    uint32_t flags[CRT_STATIC_LOCK_TABLE_MAX_ENTRIES];
    uint8_t section_bytes[CRT_GUEST_CRITICAL_SECTION_BYTES];

    if (seeded_count != NULL)
        *seeded_count = 0u;

    if (bootstrap == NULL || seeded_count == NULL ||
        !bootstrap->image_loaded || !bootstrap->imports_resolved ||
        !bootstrap->runtime.initialized ||
        bootstrap->runtime.context.memory != &bootstrap->memory ||
        entry_count == 0u ||
        entry_count > CRT_STATIC_LOCK_TABLE_MAX_ENTRIES ||
        table_entry_stride < 8u ||
        (table_guest_va & 3u) != 0u ||
        (pool_guest_va & 3u) != 0u ||
        (table_entry_stride & 3u) != 0u)
        return STRONGHOLD_PE32_BOOTSTRAP_INVALID;

    const uint64_t valid_mask = entry_count == 64u
        ? UINT64_MAX
        : ((UINT64_C(1) << entry_count) - UINT64_C(1));
    if ((expected_enabled_mask & ~valid_mask) != 0u)
        return STRONGHOLD_PE32_BOOTSTRAP_INVALID;

    const uint64_t table_bytes =
        (uint64_t)(entry_count - 1u) * table_entry_stride + 8u;
    const uint32_t enabled_count =
        (uint32_t)__builtin_popcountll(expected_enabled_mask);
    const uint64_t pool_bytes =
        (uint64_t)enabled_count * CRT_GUEST_CRITICAL_SECTION_BYTES;

    if ((uint64_t)table_guest_va + table_bytes > UINT64_C(0x100000000) ||
        (uint64_t)pool_guest_va + pool_bytes > UINT64_C(0x100000000) ||
        !stronghold_guest_memory_contains(
            &bootstrap->memory, table_guest_va, (size_t)table_bytes) ||
        !stronghold_guest_memory_contains(
            &bootstrap->memory, pool_guest_va, (size_t)pool_bytes))
        return STRONGHOLD_PE32_BOOTSTRAP_MEMORY;

    /* Validate the complete original PE contract before touching any guest
     * state: every pointer must be null and every flag must match the pinned
     * executable's recovered static-lock bitmap. */
    uint32_t pool_ordinal = 0u;
    for (uint32_t i = 0u; i < entry_count; ++i) {
        const uint32_t entry_va = table_guest_va + i * table_entry_stride;
        if (!stronghold_guest_read32(
                &bootstrap->memory, entry_va, &pointers[i]) ||
            !stronghold_guest_read32(
                &bootstrap->memory, entry_va + 4u, &flags[i]))
            return STRONGHOLD_PE32_BOOTSTRAP_MEMORY;

        const uint32_t expected_flag =
            (uint32_t)((expected_enabled_mask >> i) & UINT64_C(1));
        if (pointers[i] != 0u || flags[i] != expected_flag)
            return STRONGHOLD_PE32_BOOTSTRAP_INVALID;

        if (expected_flag != 0u) {
            const uint32_t section_va =
                pool_guest_va + pool_ordinal * CRT_GUEST_CRITICAL_SECTION_BYTES;
            if (!stronghold_guest_read_bytes(
                    &bootstrap->memory, section_va,
                    section_bytes, sizeof(section_bytes)))
                return STRONGHOLD_PE32_BOOTSTRAP_MEMORY;
            for (size_t byte = 0u; byte < sizeof(section_bytes); ++byte) {
                if (section_bytes[byte] != 0u)
                    return STRONGHOLD_PE32_BOOTSTRAP_INVALID;
            }
            ++pool_ordinal;
        }
    }

    if (enabled_count == 0u)
        return STRONGHOLD_PE32_BOOTSTRAP_INVALID;

    /* The original CRT assigns pool entries densely, incrementing its pool
     * pointer only when a table flag is one. Do not use table_index * 24. */
    pool_ordinal = 0u;
    for (uint32_t i = 0u; i < entry_count; ++i) {
        if (((expected_enabled_mask >> i) & UINT64_C(1)) == 0u)
            continue;

        const uint32_t section_va =
            pool_guest_va + pool_ordinal * CRT_GUEST_CRITICAL_SECTION_BYTES;
        if (!stronghold_win32_hle_seed_critical_section(
                &bootstrap->runtime.context, section_va))
            return STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE;

        const uint32_t entry_va = table_guest_va + i * table_entry_stride;
        if (!stronghold_guest_write32(
                &bootstrap->memory, entry_va, section_va))
            return STRONGHOLD_PE32_BOOTSTRAP_MEMORY;
        ++pool_ordinal;
    }

    *seeded_count = pool_ordinal;
    return STRONGHOLD_PE32_BOOTSTRAP_OK;
}

StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_register_function(
    StrongholdPe32Bootstrap *bootstrap,
    uint32_t guest_va,
    StrongholdRecompFunction function)
{
    if (bootstrap == NULL || !bootstrap->image_loaded ||
        !bootstrap->imports_resolved || guest_va == 0u || function == NULL)
        return STRONGHOLD_PE32_BOOTSTRAP_INVALID;

    if (stronghold_win32_hle_runtime_register_guest_function(
            &bootstrap->runtime, guest_va, function) !=
            STRONGHOLD_RECOMP_DISPATCH_OK)
        return STRONGHOLD_PE32_BOOTSTRAP_INVALID;

    if (guest_va == bootstrap->image.entry_point_va)
        bootstrap->execution_ready = true;
    return STRONGHOLD_PE32_BOOTSTRAP_OK;
}

StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_step(
    StrongholdPe32Bootstrap *bootstrap)
{
    if (bootstrap == NULL || !bootstrap->image_loaded ||
        !bootstrap->imports_resolved || !bootstrap->cpu_attached ||
        !bootstrap->execution_ready)
        return STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE;

    if (stronghold_recomp_step(
            &bootstrap->runtime.dispatch, &bootstrap->cpu) !=
            STRONGHOLD_RECOMP_DISPATCH_OK)
        return STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE;
    if (bootstrap->cpu.exception_code ==
            STRONGHOLD_WIN32_STATUS_PROCESS_EXIT ||
        bootstrap->runtime.context.process_exit_requested)
        return STRONGHOLD_PE32_BOOTSTRAP_PROCESS_EXITED;
    if (bootstrap->cpu.exception_code != 0u)
        return STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE;
    return STRONGHOLD_PE32_BOOTSTRAP_OK;
}

StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_run_steps(
    StrongholdPe32Bootstrap *bootstrap,
    uint32_t max_steps,
    uint32_t *steps_executed)
{
    uint32_t executed = 0u;
    StrongholdPe32BootstrapStatus status =
        STRONGHOLD_PE32_BOOTSTRAP_OK;

    if (steps_executed != NULL)
        *steps_executed = 0u;
    if (bootstrap == NULL || max_steps == 0u)
        return STRONGHOLD_PE32_BOOTSTRAP_INVALID;

    while (executed < max_steps) {
        status = stronghold_pe32_bootstrap_step(bootstrap);
        if (status == STRONGHOLD_PE32_BOOTSTRAP_PROCESS_EXITED) {
            ++executed;
            break;
        }
        if (status != STRONGHOLD_PE32_BOOTSTRAP_OK)
            break;
        ++executed;
    }

    if (steps_executed != NULL)
        *steps_executed = executed;
    return status;
}

uint32_t stronghold_pe32_bootstrap_entry_point(
    const StrongholdPe32Bootstrap *bootstrap)
{
    return bootstrap != NULL ? bootstrap->image.entry_point_va : 0u;
}

uint32_t stronghold_pe32_bootstrap_stack_pointer(
    const StrongholdPe32Bootstrap *bootstrap)
{
    return bootstrap != NULL ? bootstrap->cpu.esp : 0u;
}
