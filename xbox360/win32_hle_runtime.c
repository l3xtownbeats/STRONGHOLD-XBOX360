#include "win32_hle_runtime.h"
#include "win32_seh.h"

#include "win32_hle_registry.h"

#include "guest_address_space.h"
#include "guest_memory.h"

#include "monotonic_clock.h"

#include <stdlib.h>
#include <string.h>

static bool runtime_guest_ranges_overlap(
    uint64_t first_start, uint64_t first_size,
    uint64_t second_start, uint64_t second_size)
{
    const uint64_t first_end = first_start + first_size;
    const uint64_t second_end = second_start + second_size;
    return first_start < second_end && second_start < first_end;
}

bool stronghold_win32_hle_runtime_attach_tib(
    StrongholdWin32HleRuntime *runtime,
    StrongholdGuestAddressSpace *address_space)
{
    static const uint8_t zero_tib_page[
        STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES] = { 0u };
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL)
        return false;

    StrongholdGuestMemory *const memory = runtime->context.memory;
    if (runtime->tib_initialized) {
        if (address_space != NULL && !runtime->tib_address_reserved) {
            if (stronghold_guest_address_space_overlaps(
                    address_space, runtime->tib_guest_va,
                    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES) ||
                !stronghold_guest_address_space_reserve(
                    address_space, runtime->tib_guest_va,
                    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES,
                    STRONGHOLD_GUEST_REGION_RUNTIME))
                return false;
            runtime->tib_address_reserved = true;
        }
        return true;
    }

    const uint64_t memory_start = memory->guest_base;
    const uint64_t memory_end = memory_start + (uint64_t)memory->size;
    if (memory_end > UINT64_C(0x100000000) ||
        memory_end <= memory_start ||
        (address_space != NULL &&
         address_space->count >= STRONGHOLD_GUEST_ADDRESS_SPACE_MAX_REGIONS))
        return false;

    /* Start one page above the arena base so the null/low guard remains free.
     * The pinned Stronghold image is also excluded even before PE mapping adds
     * its own address-space reservation. */
    const uint64_t aligned_base =
        (memory_start + UINT64_C(0xFFF)) & ~UINT64_C(0xFFF);
    uint64_t candidate = aligned_base + UINT64_C(0x1000);
    const uint64_t image_start = STRONGHOLD_HD_PREFERRED_IMAGE_BASE;
    const uint64_t image_size = STRONGHOLD_HD_SIZE_OF_IMAGE;
    const uint64_t heap_start =
        STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_BASE;
    const uint64_t heap_size =
        STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_SIZE;

    while (candidate <= UINT32_MAX &&
           candidate + STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES <= memory_end) {
        const bool overlaps_image = runtime_guest_ranges_overlap(
            candidate, STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES,
            image_start, image_size);
        const bool overlaps_heap = runtime_guest_ranges_overlap(
            candidate, STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES,
            heap_start, heap_size);
        const bool overlaps_reserved = address_space != NULL &&
            stronghold_guest_address_space_overlaps(
                address_space, (uint32_t)candidate,
                STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES);
        if (!overlaps_image && !overlaps_heap && !overlaps_reserved &&
            stronghold_guest_memory_contains(
                memory, (uint32_t)candidate,
                STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES)) {
            bool reserved = false;
            if (address_space != NULL) {
                reserved = stronghold_guest_address_space_reserve(
                    address_space, (uint32_t)candidate,
                    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES,
                    STRONGHOLD_GUEST_REGION_RUNTIME);
                if (!reserved)
                    return false;
            }

            const uint32_t tib_va = (uint32_t)candidate;
            const bool initialized =
                stronghold_guest_write_bytes(
                    memory, tib_va, zero_tib_page, sizeof(zero_tib_page)) &&
                stronghold_guest_write32(
                    memory,
                    tib_va + STRONGHOLD_WIN32_HLE_RUNTIME_TIB_EXCEPTION_LIST_OFFSET,
                    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_EXCEPTION_CHAIN_END) &&
                stronghold_guest_write32(
                    memory,
                    tib_va + STRONGHOLD_WIN32_HLE_RUNTIME_TIB_SELF_OFFSET,
                    tib_va);
            if (!initialized) {
                if (reserved) {
                    (void)stronghold_guest_address_space_release(
                        address_space, tib_va,
                        STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES,
                        STRONGHOLD_GUEST_REGION_RUNTIME);
                }
                return false;
            }

            runtime->tib_guest_va = tib_va;
            runtime->tib_address_reserved = reserved;
            runtime->tib_initialized = true;
            return true;
        }
        candidate += UINT64_C(0x1000);
    }
    return false;
}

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
        !stronghold_guest_module_registry_init(
            &runtime->module_registry, runtime->modules,
            sizeof(runtime->modules) / sizeof(runtime->modules[0])) ||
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

    runtime->context.module_registry = &runtime->module_registry;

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


static uint32_t delay_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) |
           ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
typedef struct {
    uint32_t slot,stub,wrapper,handle_slot,proc_va,module_va;
    const char *module,*procedure;
} StrongholdDelayImport;
static bool delay_string_matches(
    const StrongholdGuestMemory *memory,uint32_t va,const char *expected)
{
    for(size_t i=0u;i<256u;++i){
        uint8_t ch=0u;
        if(!stronghold_guest_read8(memory,va+(uint32_t)i,&ch)||
           ch!=(uint8_t)expected[i])return false;
        if(ch==0u)return true;
    }
    return false;
}
static bool delay_stub_matches(
    const StrongholdGuestMemory *memory,const StrongholdDelayImport *entry)
{
    uint8_t code[37];uint32_t target;
    if(!stronghold_guest_read_bytes(memory,entry->stub,code,sizeof(code)))return false;
    if(code[0]!=0x68u||code[5]!=0xFFu||code[6]!=0x35u||
       code[11]!=0x68u||code[16]!=0x68u||code[21]!=0x68u||
       code[26]!=0xE8u||code[31]!=0xFFu||code[32]!=0x25u||
       delay_le32(code+1u)!=entry->wrapper||
       delay_le32(code+7u)!=entry->handle_slot||
       delay_le32(code+12u)!=entry->slot||
       delay_le32(code+17u)!=entry->proc_va||
       delay_le32(code+22u)!=entry->module_va||
       delay_le32(code+33u)!=entry->slot)return false;
    target=entry->stub+31u+(uint32_t)(int32_t)delay_le32(code+27u);
    return target==0x0053163Du&&
        delay_string_matches(memory,entry->module_va,entry->module)&&
        delay_string_matches(memory,entry->proc_va,entry->procedure);
}
bool stronghold_win32_hle_runtime_patch_stronghold_delayed_imports(
    StrongholdWin32HleRuntime *runtime,const StrongholdPe32Image *image)
{
    static const StrongholdDelayImport entries[]={
        {0x0063FE08u,0x00531201u,0x00531863u,0x016420B8u,
         0x0055C07Cu,0x0055C058u,"kernel32.dll","MultiByteToWideChar"},
        {0x0063FE14u,0x00531226u,0x005318D0u,0x016420B4u,
         0x0055C09Cu,0x0055C090u,"user32.dll","SetWindowLongA"}
    };
    uint32_t resolved[2],current[2];
    if(runtime==NULL||!runtime->initialized||runtime->context.memory==NULL||image==NULL)
        return false;
    if(image->machine!=STRONGHOLD_PE32_MACHINE_I386||
       image->image_base!=0x00400000u||
       image->size_of_image!=STRONGHOLD_HD_SIZE_OF_IMAGE||
       image->entry_point_va!=0x005394D4u)
        return true;
    for(size_t i=0u;i<2u;++i){
        StrongholdPe32Import symbol={0};
        if(!stronghold_guest_memory_contains(
                runtime->context.memory,entries[i].slot,4u)||
           !delay_stub_matches(runtime->context.memory,&entries[i])||
           !stronghold_guest_read32(
                runtime->context.memory,entries[i].slot,&current[i]))
            return false;
        (void)strcpy(symbol.module,entries[i].module);
        (void)strcpy(symbol.name,entries[i].procedure);
        if(!stronghold_win32_import_resolve(
                &runtime->imports,&symbol,&resolved[i]))
            return false;
        if(current[i]!=entries[i].stub&&current[i]!=resolved[i])
            return false;
    }
    for(size_t i=0u;i<2u;++i){
        if(current[i]!=resolved[i]&&!stronghold_guest_write32(
                runtime->context.memory,entries[i].slot,resolved[i]))
            return false;
    }
    return true;
}


StrongholdWin32HleRuntimeResult stronghold_win32_hle_runtime_install_builtin_modules(
    StrongholdWin32HleRuntime *runtime,
    StrongholdGuestAddressSpace *address_space)
{
    static const char *const module_names[
        STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_COUNT] = {
        "kernel32.dll", "user32.dll", "winmm.dll", "ddraw.dll", "gdi32.dll",
        "ntdll.dll"
    };
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL || address_space == NULL)
        return STRONGHOLD_WIN32_HLE_RUNTIME_INVALID;
    if (runtime->builtin_modules_installed)
        return STRONGHOLD_WIN32_HLE_RUNTIME_OK;

    const size_t module_count =
        STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_COUNT;
    const uint32_t image_size = STRONGHOLD_WIN32_HLE_SYNTHETIC_IMAGE_SIZE;
    if (address_space->count > STRONGHOLD_GUEST_ADDRESS_SPACE_MAX_REGIONS -
                                  module_count ||
        runtime->module_registry.count > runtime->module_registry.capacity ||
        module_count > runtime->module_registry.capacity -
                           runtime->module_registry.count ||
        runtime->dispatch.count > runtime->dispatch.capacity ||
        STRONGHOLD_WIN32_HLE_SYNTHETIC_MAX_EXPORTS >
            runtime->dispatch.capacity - runtime->dispatch.count)
        return STRONGHOLD_WIN32_HLE_RUNTIME_REGISTRY_ERROR;

    for (size_t i = 0u; i < module_count; ++i) {
        const uint32_t base = STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
                              (uint32_t)i * image_size;
        if (!stronghold_guest_memory_contains(
                runtime->context.memory, base, image_size) ||
            stronghold_guest_address_space_overlaps(
                address_space, base, image_size) ||
            stronghold_guest_module_find(&runtime->module_registry,
                                         module_names[i]) != NULL)
            return STRONGHOLD_WIN32_HLE_RUNTIME_INVALID;
    }

    size_t reserved = 0u;
    for (; reserved < module_count; ++reserved) {
        const uint32_t base = STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
                              (uint32_t)reserved * image_size;
        if (!stronghold_guest_address_space_reserve(
                address_space, base, image_size, STRONGHOLD_GUEST_REGION_MODULE))
            break;
    }
    if (reserved != module_count) {
        while (reserved != 0u) {
            --reserved;
            const uint32_t base = STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
                                  (uint32_t)reserved * image_size;
            (void)stronghold_guest_address_space_release(
                address_space, base, image_size, STRONGHOLD_GUEST_REGION_MODULE);
        }
        return STRONGHOLD_WIN32_HLE_RUNTIME_INVALID;
    }

    for (size_t i = 0u; i < module_count; ++i) {
        const uint32_t base = STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE +
                              (uint32_t)i * image_size;
        StrongholdPe32Image *const image = &runtime->builtin_module_images[i];
        if (stronghold_win32_hle_build_synthetic_module(
                runtime->context.memory, &runtime->dispatch,
                module_names[i], base, image) !=
                STRONGHOLD_WIN32_HLE_REGISTRY_OK ||
            stronghold_win32_hle_runtime_register_module(
                runtime, module_names[i], image) != STRONGHOLD_GUEST_MODULE_OK ||
            !stronghold_win32_hle_set_builtin_module_guest_base(
                &runtime->context, module_names[i], base))
            return STRONGHOLD_WIN32_HLE_RUNTIME_REGISTRY_ERROR;
    }

    runtime->builtin_modules_installed = true;
    return STRONGHOLD_WIN32_HLE_RUNTIME_OK;
}

StrongholdGuestModuleResult stronghold_win32_hle_runtime_register_module(
    StrongholdWin32HleRuntime *runtime,
    const char *module_name,
    const StrongholdPe32Image *image)
{
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL || module_name == NULL || image == NULL ||
        !stronghold_guest_memory_contains(
            runtime->context.memory, image->image_base, image->size_of_image))
        return STRONGHOLD_GUEST_MODULE_INVALID;
    return stronghold_guest_module_register(
        &runtime->module_registry, module_name, image);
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
    if (!stronghold_win32_hle_runtime_attach_tib(runtime, address_space))
        return STRONGHOLD_PE32_LOAD_INVALID;

    const StrongholdPe32LoadResult result = stronghold_pe32_load_image(
        file_data, file_size, runtime->context.memory, address_space,
        &runtime->imports, image, unresolved_index);
    if (result == STRONGHOLD_PE32_LOAD_READY ||
        result == STRONGHOLD_PE32_LOAD_IMPORTS_FAILED) {
        if (!stronghold_win32_hle_runtime_patch_stronghold_delayed_imports(
                runtime, image))
            return STRONGHOLD_PE32_LOAD_MAP_FAILED;
        if (stronghold_win32_hle_runtime_register_module(
                runtime, "Stronghold.exe", image) != STRONGHOLD_GUEST_MODULE_OK)
            return STRONGHOLD_PE32_LOAD_MAP_FAILED;
        if (image->machine == STRONGHOLD_PE32_MACHINE_I386 &&
            image->image_base != 0u)
            (void)stronghold_win32_hle_set_main_module(
                &runtime->context, image->image_base, "Stronghold.exe");
    }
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

bool stronghold_win32_hle_runtime_set_stack_bounds(
    StrongholdWin32HleRuntime *runtime,
    uint32_t stack_base,
    uint32_t stack_limit)
{
    if (runtime == NULL || !runtime->initialized ||
        runtime->context.memory == NULL || stack_limit == 0u ||
        stack_base <= stack_limit ||
        (stack_base & 0xFFFu) != 0u ||
        (stack_limit & 0xFFFu) != 0u)
        return false;

    if (!stronghold_win32_hle_runtime_attach_tib(runtime, NULL))
        return false;

    if (runtime->tib_stack_bounds_initialized) {
        return runtime->tib_stack_base == stack_base &&
            runtime->tib_stack_limit == stack_limit;
    }

    const uint64_t stack_bytes64 =
        (uint64_t)stack_base - (uint64_t)stack_limit;
    if (stack_bytes64 == 0u || stack_bytes64 > SIZE_MAX ||
        !stronghold_guest_memory_contains(
            runtime->context.memory, stack_limit, (size_t)stack_bytes64))
        return false;

    const uint64_t tib_base = runtime->tib_guest_va;
    const uint64_t stack_base_field = tib_base +
        STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_BASE_OFFSET;
    const uint64_t stack_limit_field = tib_base +
        STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_LIMIT_OFFSET;
    if (stack_base_field > UINT32_MAX || stack_limit_field > UINT32_MAX ||
        !stronghold_guest_memory_contains(
            runtime->context.memory, (uint32_t)stack_base_field, 4u) ||
        !stronghold_guest_memory_contains(
            runtime->context.memory, (uint32_t)stack_limit_field, 4u))
        return false;

    if (!stronghold_guest_write32(
            runtime->context.memory, (uint32_t)stack_base_field, stack_base) ||
        !stronghold_guest_write32(
            runtime->context.memory, (uint32_t)stack_limit_field, stack_limit)) {
        (void)stronghold_guest_write32(
            runtime->context.memory, (uint32_t)stack_base_field, 0u);
        (void)stronghold_guest_write32(
            runtime->context.memory, (uint32_t)stack_limit_field, 0u);
        return false;
    }

    runtime->tib_stack_base = stack_base;
    runtime->tib_stack_limit = stack_limit;
    runtime->tib_stack_bounds_initialized = true;
    return true;
}

bool stronghold_win32_hle_runtime_attach_cpu(
    StrongholdWin32HleRuntime *runtime,
    StrongholdX86CpuState *cpu)
{
    if (runtime == NULL || cpu == NULL || !runtime->initialized ||
        runtime->context.memory == NULL ||
        !stronghold_win32_hle_runtime_attach_tib(runtime, NULL))
        return false;

    if (!stronghold_x86_cpu_bind_runtime(
            cpu, runtime->context.memory, &runtime->dispatch))
        return false;
    cpu->fs_base = runtime->tib_guest_va;
    cpu->seh_scratch_base = STRONGHOLD_WIN32_SEH_SCRATCH_BASE;
    cpu->seh_scratch_size = STRONGHOLD_WIN32_SEH_SCRATCH_SIZE;
    cpu->seh_scratch_top = STRONGHOLD_WIN32_SEH_SCRATCH_BASE +
        STRONGHOLD_WIN32_SEH_SCRATCH_SIZE;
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
