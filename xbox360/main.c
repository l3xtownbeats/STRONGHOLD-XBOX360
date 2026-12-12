// Native Xbox 360 Stronghold asset probe and first SHBE/MAP renderer.
// This is an incremental port milestone: it reads the original data files and
// displays a decoded Stronghold image through Xenos. Campaign/game logic is not
// yet integrated.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(STRONGHOLD_K2_DEMO_ONLY)
#include "StrongholdK2_shaders.h"
#elif defined(STRONGHOLD_K3_MAP_ONLY)
#include "StrongholdK3_shaders.h"
#elif defined(STRONGHOLD_XENIA_PROFILE)
#include "StrongholdXeniaProfile_shaders.h"
#else
#include "StrongholdHD_shaders.h"
#endif
#include "asset_probe.h"
#include "../game/locale_runtime.h"
#include "../game/main_menu_text.h"
#include "../game/mission_text_runtime.h"
#include "../game/campaign_text.h"
#include "baked_atlas_pages.h"
#include "camera.h"
#include "display_fit.h"
#include "crash_handler.h"
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE) || defined(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS)
#include "frame_profile.h"
#endif
#include "gamepad_state.h"
#include "pad_commands.h"
#include "gamepad_win32_adapter.h"
#include "gm1_decode.h"
#include "monotonic_clock.h"
#include "map_decode.h"
#include "map_gpu.h"
#include "map_preview_mesh.h"
#include "map_directory.h"
#include "map_world.h"
#include "map_gm1_crosswalk.h"
#include "map_gm1_draw_list.h"
#include "map_gm1_catalog.h"
#include "map_gm1_binding.h"
#include "map_gm1_placement.h"
#include "map_gm1_scene.h"
#include "map_gm1_scene_store.h"
#include "map_tiles.h"
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
#include "pe32_bootstrap.h"
#include "pe32_image.h"
#include "win32_seh.h"
#include "guest_frame.h"
#include "guest_memory.h"
#include "guest_module_registry.h"
#include "guest_heap.h"
#include "stronghold_hd_full_closure_registry.h"
#endif
#include "platform_file.h"
#include "resource_budget.h"
#include "shbe_decode.h"
#include "xenos_draw.h"
#if defined(STRONGHOLD_XENIA_PROFILE)
#include "xenia_headless_present.h"
static StrongholdXeniaPresent xenia_present_state;
#endif
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/xam.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/splash.h"
#include "xsdk/text.h"
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
#include "xsdk/thread.h"
#endif
#include "xsdk/texture.h"

enum {
    SPLASH_MS = 600,
    BUFFERS = 2,
    SWAP_INTERVAL = 1,
    BEGIN_TIMEOUT_MS = 5000,
    FENCE_TIMEOUT_MS = 1000,
    CLEAR_ARGB = 0xFF101820,
    TEXT_ARGB = 0xFFFFFFFF,
    QUAD_VERTICES = 6,
    QUAD_FLOATS = 4,
    QUAD_VERTEX_BYTES = QUAD_VERTICES * QUAD_FLOATS * 4,
    MAX_MAP_FILE_BYTES = 8 * 1024 * 1024,
    MAX_MAP_SECTION_BYTES = 8 * 1024 * 1024,
    MAX_BAKED_IMAGE_FILE_BYTES = 8 * 1024 * 1024
};

typedef struct {
    XsdkTexture texture;
    XsdkSamplerState sampler;
    uint32_t width;
    uint32_t height;
    uint32_t budget_bytes;
    char path[256];
    bool loaded;
} StrongholdImage;

static StrongholdTextureBudget runtime_texture_budget;
static StrongholdMapGm1Catalog runtime_gm1_catalog;
static StrongholdMapGm1SceneStore runtime_map_gm1_scene;
static StrongholdLocaleRuntime runtime_ru_locale;
static StrongholdMissionTextRuntime runtime_ru_missions;
static char runtime_ru_menu_line[256] = "РУССКОЕ МЕНЮ: каталог не загружен";
static char runtime_ru_mission_line[256] = "МИССИЯ 1: текст недоступен";
static char runtime_ru_mission_hint_line[256] = "ПОДСКАЗКА 1: недоступна";

#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
static StrongholdPe32Bootstrap runtime_full_closure_bootstrap;
static bool runtime_full_closure_bootstrap_initialized;
static bool runtime_full_closure_bootstrap_ready;
static volatile uint32_t runtime_full_closure_process_exited;
static volatile uint32_t runtime_full_closure_faulted;
static volatile uint32_t runtime_full_closure_dispatch_count;
static volatile uint32_t runtime_full_closure_last_heartbeat;

enum {
    STRONGHOLD_GUEST_THREAD_STACK_BYTES = 1024u * 1024u,
    STRONGHOLD_GUEST_FRAME_MAX_WIDTH = 1920u,
    STRONGHOLD_GUEST_FRAME_MAX_HEIGHT = 1080u
};

typedef struct {
    StrongholdPe32Bootstrap *bootstrap;
    HANDLE frame_ready_event;
    HANDLE frame_consumed_event;
    volatile uint32_t sequence;
    volatile uint32_t shutting_down;
    uint32_t pixels_va;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
} StrongholdGuestFrameBridge;

static StrongholdGuestFrameBridge runtime_full_closure_frame_bridge;
static HANDLE runtime_full_closure_guest_thread;
static bool runtime_full_closure_guest_thread_started;
static uint8_t *runtime_full_closure_guest_rgba;
static size_t runtime_full_closure_guest_rgba_capacity;
static StrongholdImage runtime_full_closure_guest_image;
static bool runtime_full_closure_renderer_ready;

static uint32_t runtime_full_closure_guest_worker(void *user);

static void runtime_full_closure_guest_yield(void *user)
{
    (void)user;
    (void)xsdk_thread_sleep(1u);
}

static void runtime_full_closure_guest_frame_fail(
    StrongholdGuestFrameBridge *bridge)
{
    if (bridge == NULL)
        return;
    if (bridge->bootstrap != NULL &&
        bridge->bootstrap->cpu.exception_code == 0u)
        bridge->bootstrap->cpu.exception_code =
            STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
    __atomic_store_n(&runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
}

static void runtime_full_closure_guest_present(
    void *user,
    uint32_t pixels_va,
    uint32_t width,
    uint32_t height,
    uint32_t pitch)
{
    StrongholdGuestFrameBridge *const bridge =
        (StrongholdGuestFrameBridge *)user;
    if (bridge == NULL || bridge->bootstrap == NULL)
        return;

    if (__atomic_load_n(&bridge->shutting_down, __ATOMIC_ACQUIRE) != 0u) {
        bridge->bootstrap->cpu.exception_code =
            STRONGHOLD_WIN32_STATUS_PROCESS_EXIT;
        return;
    }
    if (pixels_va == 0u || width == 0u || height == 0u ||
        width > STRONGHOLD_GUEST_FRAME_MAX_WIDTH ||
        height > STRONGHOLD_GUEST_FRAME_MAX_HEIGHT ||
        (uint64_t)pitch < (uint64_t)width * 2u ||
        (pitch & 1u) != 0u) {
        xsdk_log_write(
            "FULL_CLOSURE_DDRAW_FRAME=REJECT pixels=0x%08X size=%ux%u pitch=%u",
            (unsigned)pixels_va, (unsigned)width, (unsigned)height,
            (unsigned)pitch);
        runtime_full_closure_guest_frame_fail(bridge);
        return;
    }

    bridge->pixels_va = pixels_va;
    bridge->width = width;
    bridge->height = height;
    bridge->pitch = pitch;
    (void)__atomic_add_fetch(&bridge->sequence, 1u, __ATOMIC_RELEASE);

    NTSTATUS status = NtSetEvent(bridge->frame_ready_event, NULL);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "FULL_CLOSURE_DDRAW_FRAME=SIGNAL_FAILED status=0x%08X",
            (unsigned)status);
        runtime_full_closure_guest_frame_fail(bridge);
        return;
    }

    status = NtWaitForSingleObjectEx(
        bridge->frame_consumed_event, USER_MODE, 0u, NULL);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "FULL_CLOSURE_DDRAW_FRAME=ACK_WAIT_FAILED status=0x%08X",
            (unsigned)status);
        runtime_full_closure_guest_frame_fail(bridge);
        return;
    }

    if (__atomic_load_n(&bridge->shutting_down, __ATOMIC_ACQUIRE) != 0u) {
        bridge->bootstrap->cpu.exception_code =
            STRONGHOLD_WIN32_STATUS_PROCESS_EXIT;
    } else if (__atomic_load_n(
                   &runtime_full_closure_faulted, __ATOMIC_ACQUIRE) != 0u) {
        bridge->bootstrap->cpu.exception_code =
            STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
    }
}

static bool runtime_full_closure_start_guest_worker(void)
{
    StrongholdGuestFrameBridge *const bridge =
        &runtime_full_closure_frame_bridge;
    StrongholdWin32HleContext *const context =
        &runtime_full_closure_bootstrap.runtime.context;
    memset(bridge, 0, sizeof(*bridge));
    bridge->bootstrap = &runtime_full_closure_bootstrap;

    NTSTATUS status = NtCreateEvent(
        &bridge->frame_ready_event, NULL, SYNCHRONIZATION_EVENT, 0u);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "FULL_CLOSURE_GUEST_THREAD=FAIL create_frame_ready_event status=0x%08X",
            (unsigned)status);
        return false;
    }
    status = NtCreateEvent(
        &bridge->frame_consumed_event, NULL, SYNCHRONIZATION_EVENT, 0u);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "FULL_CLOSURE_GUEST_THREAD=FAIL create_frame_consumed_event status=0x%08X",
            (unsigned)status);
        (void)NtClose(bridge->frame_ready_event);
        bridge->frame_ready_event = 0u;
        return false;
    }

    stronghold_win32_hle_set_yield(
        context, runtime_full_closure_guest_yield, NULL);
    stronghold_ddraw_hle_set_present(
        context, runtime_full_closure_guest_present, bridge);

    uint32_t current_hardware_thread = xsdk_thread_hardware_thread();
    if (current_hardware_thread >= XSDK_HARDWARE_THREADS)
        current_hardware_thread = 0u;
    const uint32_t guest_hardware_thread =
        (current_hardware_thread + 2u) % XSDK_HARDWARE_THREADS;

    status = xsdk_thread_create_on(
        &runtime_full_closure_guest_thread,
        STRONGHOLD_GUEST_THREAD_STACK_BYTES,
        runtime_full_closure_guest_worker,
        &runtime_full_closure_bootstrap,
        guest_hardware_thread);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write(
            "FULL_CLOSURE_GUEST_THREAD=FAIL create status=0x%08X hardware_thread=%u",
            (unsigned)status, (unsigned)guest_hardware_thread);
        stronghold_ddraw_hle_set_present(context, NULL, NULL);
        stronghold_win32_hle_set_yield(context, NULL, NULL);
        (void)NtClose(bridge->frame_consumed_event);
        (void)NtClose(bridge->frame_ready_event);
        bridge->frame_consumed_event = 0u;
        bridge->frame_ready_event = 0u;
        return false;
    }
    runtime_full_closure_guest_thread_started = true;
    xsdk_log_write(
        "FULL_CLOSURE_GUEST_THREAD=STARTED hardware_thread=%u stack_bytes=%u "
        "frame_sync=kernel_events",
        (unsigned)guest_hardware_thread,
        (unsigned)STRONGHOLD_GUEST_THREAD_STACK_BYTES);
    return true;
}

static bool run_experimental_full_closure_pe_boot(void)
{
    if (!runtime_full_closure_renderer_ready) {
        xsdk_log_write(
            "FULL_CLOSURE_PE_BOOT=FAIL reason=xenos_renderer_not_ready");
        return false;
    }

    size_t pe_bytes = 0u;
    uint8_t *const pe_data = stronghold_platform_read_file(
        "game:/GameData/Stronghold.exe.bin", 4u * 1024u * 1024u, &pe_bytes);
    if (pe_data == NULL) {
        xsdk_log_write(
            "FULL_CLOSURE_PE_BOOT=FAIL missing game:/GameData/Stronghold.exe.bin");
        return false;
    }

    if (!stronghold_pe32_bootstrap_init(&runtime_full_closure_bootstrap)) {
        free(pe_data);
        xsdk_log_write("FULL_CLOSURE_PE_BOOT=FAIL bootstrap_init");
        return false;
    }
    runtime_full_closure_bootstrap_initialized = true;

    /* The original PE uses Win32 file APIs for GameData, samples, streams,
     * and enumerated resources. Bind the real XAM/Nt* FATX file backend before
     * the first guest instruction can execute; a context with NULL file
     * callbacks is only suitable for CPU diagnostics, not game runtime. */
    if (!stronghold_platform_bind_win32_hle_file_ops(
            &runtime_full_closure_bootstrap.runtime.context)) {
        xsdk_log_write(
            "FULL_CLOSURE_PE_BOOT=FAIL reason=win32_file_backend_bind");
        stronghold_pe32_bootstrap_destroy(&runtime_full_closure_bootstrap);
        runtime_full_closure_bootstrap_initialized = false;
        return false;
    }
    xsdk_log_write(
        "FULL_CLOSURE_WIN32_FILE_BACKEND=READY path=game:/GameData");

    const StrongholdPe32BootstrapStatus load_status =
        stronghold_pe32_bootstrap_load(
            &runtime_full_closure_bootstrap, pe_data, pe_bytes);
    free(pe_data);

    if (load_status != STRONGHOLD_PE32_BOOTSTRAP_OK ||
        !runtime_full_closure_bootstrap.execution_ready) {
        xsdk_log_write(
            "FULL_CLOSURE_PE_BOOT=FAIL load_status=%u unresolved=%u ready=%u",
            (unsigned)load_status,
            (unsigned)runtime_full_closure_bootstrap.unresolved_count,
            (unsigned)runtime_full_closure_bootstrap.execution_ready);
        stronghold_pe32_bootstrap_destroy(&runtime_full_closure_bootstrap);
        runtime_full_closure_bootstrap_initialized = false;
        return false;
    }

    uint32_t critical_section_init_guest_va = 0u;
    const StrongholdPe32BootstrapStatus seed_status =
        stronghold_pe32_bootstrap_seed_kernel32_export(
            &runtime_full_closure_bootstrap,
            "InitializeCriticalSectionAndSpinCount",
            UINT32_C(0x01641EF4),
            &critical_section_init_guest_va);
    if (seed_status != STRONGHOLD_PE32_BOOTSTRAP_OK) {
        xsdk_log_write(
            "FULL_CLOSURE_PE_BOOT=FAIL crt_bootstrap_export_seed status=%u",
            (unsigned)seed_status);
        stronghold_pe32_bootstrap_destroy(&runtime_full_closure_bootstrap);
        runtime_full_closure_bootstrap_initialized = false;
        return false;
    }
    xsdk_log_write(
        "FULL_CLOSURE_BOOTSTRAP_EXPORT_SEED name=InitializeCriticalSectionAndSpinCount "
        "slot=0x01641EF4 guest_va=0x%08X source=synthetic_kernel32_export",
        (unsigned)critical_section_init_guest_va);

    /* Stronghold HD 1.11's CRT constructor path can acquire statically
     * reserved locks before its later _mtinitlocks pass at 0x0053F62B.
     * Seed only the binary-verified 36-entry table: flags 0x000775DB,
     * dense 24-byte pool at 0x01641A48. This prepares Win32 runtime state;
     * it does not replace or skip any original game/CRT function. */
    uint32_t crt_static_lock_count = 0u;
    const StrongholdPe32BootstrapStatus crt_lock_status =
        stronghold_pe32_bootstrap_seed_static_critical_sections(
            &runtime_full_closure_bootstrap,
            UINT32_C(0x0063F2F0),
            UINT32_C(0x01641A48),
            36u,
            8u,
            UINT64_C(0x000775DB),
            &crt_static_lock_count);
    if (crt_lock_status != STRONGHOLD_PE32_BOOTSTRAP_OK ||
        crt_static_lock_count != 14u) {
        xsdk_log_write(
            "FULL_CLOSURE_PE_BOOT=FAIL crt_static_lock_seed status=%u seeded=%u",
            (unsigned)crt_lock_status,
            (unsigned)crt_static_lock_count);
        stronghold_pe32_bootstrap_destroy(&runtime_full_closure_bootstrap);
        runtime_full_closure_bootstrap_initialized = false;
        return false;
    }
    xsdk_log_write(
        "FULL_CLOSURE_CRT_STATIC_LOCKS=SEEDED table=0x0063F2F0 pool=0x01641A48 "
        "entries=36 count=%u flags=0x000775DB",
        (unsigned)crt_static_lock_count);

    runtime_full_closure_bootstrap_ready = true;
    __atomic_store_n(&runtime_full_closure_process_exited, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&runtime_full_closure_faulted, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&runtime_full_closure_dispatch_count, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&runtime_full_closure_last_heartbeat, 0u, __ATOMIC_RELEASE);
    xsdk_log_write(
        "FULL_CLOSURE_PE_BOOT=READY entry=0x%08X esp=0x%08X lifted=%u",
        (unsigned)stronghold_pe32_bootstrap_entry_point(
            &runtime_full_closure_bootstrap),
        (unsigned)stronghold_pe32_bootstrap_stack_pointer(
            &runtime_full_closure_bootstrap),
        (unsigned)stronghold_hd_full_closure_function_count());
    if (!runtime_full_closure_start_guest_worker()) {
        stronghold_pe32_bootstrap_destroy(&runtime_full_closure_bootstrap);
        runtime_full_closure_bootstrap_initialized = false;
        runtime_full_closure_bootstrap_ready = false;
        return false;
    }
    xsdk_log_write(
        "FULL_CLOSURE_GUEST=WORKER_STARTED logic_thread=dedicated "
        "render_thread=main dispatch_quantum=1");
    return true;
}

static void log_full_closure_guest_ascii(
    const char *label,
    const StrongholdGuestMemory *memory,
    uint32_t guest_va)
{
    char sample[65];
    size_t used = 0u;
    bool readable = guest_va != 0u && memory != NULL;
    while (readable && used + 1u < sizeof(sample)) {
        const uint64_t address = (uint64_t)guest_va + used;
        uint8_t value = 0u;
        if (address > UINT32_MAX ||
            !stronghold_guest_read8(memory, (uint32_t)address, &value)) {
            readable = false;
            break;
        }
        if (value == 0u)
            break;
        if (value < 0x20u || value > 0x7Eu) {
            readable = false;
            break;
        }
        sample[used++] = (char)value;
    }
    sample[used] = '\0';
    xsdk_log_write(
        "FULL_CLOSURE_FAULT_STRING label=%s va=0x%08X readable=%u bytes=%u text=\"%s\"",
        label, (unsigned)guest_va, (unsigned)readable,
        (unsigned)used, sample);
}

static void log_full_closure_heap_state(
    const char *label,
    uint32_t handle,
    const StrongholdGuestHeap *heap)
{
    if (heap == NULL || heap->blocks == NULL) {
        xsdk_log_write(
            "FULL_CLOSURE_HEAP_STATE label=%s handle=0x%08X valid=0",
            label, (unsigned)handle);
        return;
    }

    uint32_t free_blocks = 0u;
    uint32_t used_blocks = 0u;
    uint32_t total_free = 0u;
    uint32_t largest_free = 0u;
    for (size_t i = 0u; i < heap->block_count; ++i) {
        const StrongholdGuestHeapBlock *const block = &heap->blocks[i];
        if (block->free) {
            ++free_blocks;
            total_free += block->size;
            if (block->size > largest_free)
                largest_free = block->size;
        } else {
            ++used_blocks;
        }
    }

    xsdk_log_write(
        "FULL_CLOSURE_HEAP_STATE label=%s handle=0x%08X base=0x%08X size=%u "
        "blocks=%u/%u free=%u used=%u total_free=%u largest_free=%u",
        label, (unsigned)handle, (unsigned)heap->guest_base,
        (unsigned)heap->size, (unsigned)heap->block_count,
        (unsigned)heap->block_capacity, (unsigned)free_blocks,
        (unsigned)used_blocks, (unsigned)total_free,
        (unsigned)largest_free);
}

static void log_full_closure_guest_context(
    const StrongholdPe32Bootstrap *bootstrap,
    const char *reason)
{
    if (bootstrap == NULL)
        return;
    const StrongholdX86CpuState *const cpu = &bootstrap->cpu;
    xsdk_log_write(
        "FULL_CLOSURE_GUEST_CONTEXT reason=%s eip=0x%08X esp=0x%08X "
        "exception=0x%08X process_exit_requested=%u process_exit_code=0x%08X",
        reason != NULL ? reason : "UNKNOWN",
        (unsigned)cpu->eip,
        (unsigned)cpu->gpr[STRONGHOLD_X86_ESP],
        (unsigned)cpu->exception_code,
        (unsigned)bootstrap->runtime.context.process_exit_requested,
        (unsigned)bootstrap->runtime.context.process_exit_code);
    const StrongholdGuestMemory *const memory = &bootstrap->memory;
    xsdk_log_write(
        "FULL_CLOSURE_CPU_CONTEXT host=0x%08X expected_host=0x%08X "
        "host_match=%u memory=0x%08X dispatch=0x%08X thread=%u depth=%u",
        (unsigned)(uintptr_t)cpu->host_context,
        (unsigned)(uintptr_t)&bootstrap->runtime.context,
        (unsigned)(cpu->host_context == &bootstrap->runtime.context),
        (unsigned)(uintptr_t)cpu->memory,
        (unsigned)(uintptr_t)cpu->dispatch,
        (unsigned)cpu->thread_id, (unsigned)cpu->dispatch_depth);

    /*
     * Keep the compact TLS snapshot at the start of the exit/fault report.
     * The verbose SEH/dispatch trace can fill the title log before the TLS
     * state is reached, hiding the evidence needed to diagnose CRT startup.
     */
    const StrongholdWin32HleContext *const early_hle =
        &bootstrap->runtime.context;
    const StrongholdWin32HleTlsDiagnostics *const early_tls =
        &early_hle->tls_diagnostics;
    xsdk_log_write(
        "FULL_CLOSURE_TLS_EARLY thread=%u alloc_calls=%u alloc_result=0x%08X "
        "alloc_return=0x%08X get_calls=%u get_index=%u get_valid=%u "
        "get_value=0x%08X get_error=%u set_calls=%u set_index=%u "
        "set_value=0x%08X set_result=%u",
        (unsigned)(cpu->thread_id == 0u ? 1u : cpu->thread_id),
        (unsigned)early_tls->alloc_calls,
        (unsigned)early_tls->alloc_last_result,
        (unsigned)early_tls->alloc_return_address,
        (unsigned)early_tls->get_calls,
        (unsigned)early_tls->get_last_index,
        (unsigned)early_tls->get_last_valid,
        (unsigned)early_tls->get_last_value,
        (unsigned)early_tls->get_last_error,
        (unsigned)early_tls->set_calls,
        (unsigned)early_tls->set_last_index,
        (unsigned)early_tls->set_last_value,
        (unsigned)early_tls->set_last_result);
    const StrongholdWin32HleFlsDiagnostics *const early_fls =
        &early_hle->fls_diagnostics;
    xsdk_log_write(
        "FULL_CLOSURE_FLS_API alloc_calls=%u callback=0x%08X "
        "alloc_result=0x%08X free_calls=%u free_index=%u free_result=%u "
        "get_calls=%u set_calls=%u",
        (unsigned)early_fls->alloc_calls,
        (unsigned)early_fls->alloc_last_callback,
        (unsigned)early_fls->alloc_last_result,
        (unsigned)early_fls->free_calls,
        (unsigned)early_fls->free_last_index,
        (unsigned)early_fls->free_last_result,
        (unsigned)early_fls->get_calls,
        (unsigned)early_fls->set_calls);
    uint32_t early_ptd_index = UINT32_MAX;
    uint32_t early_api_cache_index = UINT32_MAX;
    const bool early_ptd_index_read = stronghold_guest_read32(
        memory, UINT32_C(0x0063F2E0), &early_ptd_index);
    const bool early_api_cache_index_read = stronghold_guest_read32(
        memory, UINT32_C(0x0063F2E4), &early_api_cache_index);
    xsdk_log_write(
        "FULL_CLOSURE_TLS_GUEST_GLOBAL ptd_index=0x%08X readable=%u "
        "api_cache_index=0x%08X readable=%u",
        (unsigned)early_ptd_index, (unsigned)early_ptd_index_read,
        (unsigned)early_api_cache_index,
        (unsigned)early_api_cache_index_read);

    uint32_t onexit_begin = 0u;
    uint32_t onexit_end = 0u;
    const bool onexit_begin_read = stronghold_guest_read32(
        memory, UINT32_C(0x01643234), &onexit_begin);
    const bool onexit_end_read = stronghold_guest_read32(
        memory, UINT32_C(0x01643230), &onexit_end);
    xsdk_log_write(
        "FULL_CLOSURE_CRT_ONEXIT_TABLE begin=0x%08X/%u end=0x%08X/%u",
        (unsigned)onexit_begin, (unsigned)onexit_begin_read,
        (unsigned)onexit_end, (unsigned)onexit_end_read);
    for (uint32_t init_index = 0u; init_index < 7u; ++init_index) {
        uint32_t init_target = 0u;
        const uint32_t init_va =
            UINT32_C(0x0055272C) + init_index * sizeof(uint32_t);
        const bool init_read =
            stronghold_guest_read32(memory, init_va, &init_target);
        xsdk_log_write(
            "FULL_CLOSURE_CRT_INIT_ENTRY index=%u va=0x%08X "
            "target=0x%08X readable=%u",
            (unsigned)init_index, (unsigned)init_va,
            (unsigned)init_target, (unsigned)init_read);
    }

    const uint32_t early_thread_id =
        cpu->thread_id == 0u ? 1u : cpu->thread_id;
    for (size_t early_slot_index = 0u;
         early_slot_index < STRONGHOLD_WIN32_HLE_TLS_SLOTS &&
         early_slot_index < 16u; ++early_slot_index) {
        if (!early_hle->tls_used[early_slot_index])
            continue;
        uint32_t early_value = 0u;
        bool early_thread_found = false;
        for (size_t early_thread_index = 0u;
             early_thread_index < STRONGHOLD_WIN32_HLE_TLS_THREADS;
             ++early_thread_index) {
            const StrongholdWin32HleTlsThread *const early_thread =
                &early_hle->tls_threads[early_thread_index];
            if (early_thread->active &&
                early_thread->thread_id == early_thread_id) {
                early_value = early_thread->values[early_slot_index];
                early_thread_found = true;
                break;
            }
        }
        xsdk_log_write(
            "FULL_CLOSURE_TLS_SLOT index=%u used=1 thread_found=%u value=0x%08X",
            (unsigned)early_slot_index, (unsigned)early_thread_found,
            (unsigned)early_value);
    }

    for (size_t early_slot_index = 0u;
         early_slot_index < STRONGHOLD_WIN32_HLE_TLS_SLOTS &&
         early_slot_index < 16u; ++early_slot_index) {
        if (!early_hle->fls_used[early_slot_index])
            continue;
        uint32_t early_value = 0u;
        bool early_thread_found = false;
        for (size_t early_thread_index = 0u;
             early_thread_index < STRONGHOLD_WIN32_HLE_TLS_THREADS;
             ++early_thread_index) {
            const StrongholdWin32HleTlsThread *const early_thread =
                &early_hle->tls_threads[early_thread_index];
            if (early_thread->active &&
                early_thread->thread_id == early_thread_id) {
                early_value = early_thread->fls_values[early_slot_index];
                early_thread_found = true;
                break;
            }
        }
        xsdk_log_write(
            "FULL_CLOSURE_FLS_SLOT index=%u used=1 thread_found=%u value=0x%08X",
            (unsigned)early_slot_index, (unsigned)early_thread_found,
            (unsigned)early_value);
    }

    /*
     * The original CRT's PTD accessors at 0x0053ED90 and 0x0053EE07 read
     * dwords at PTD offsets 0x1F8 and 0x1FC. Capture the backing allocation
     * from the FLS namespace and those fields; never synthesize guest CRT state.
     */
    uint32_t ptd_guest_va = 0u;
    bool ptd_thread_found = false;
    const bool ptd_slot_valid =
        early_ptd_index_read &&
        early_ptd_index < STRONGHOLD_WIN32_HLE_TLS_SLOTS &&
        early_hle->fls_used[early_ptd_index];
    if (ptd_slot_valid) {
        for (size_t ptd_thread_index = 0u;
             ptd_thread_index < STRONGHOLD_WIN32_HLE_TLS_THREADS;
             ++ptd_thread_index) {
            const StrongholdWin32HleTlsThread *const ptd_thread =
                &early_hle->tls_threads[ptd_thread_index];
            if (ptd_thread->active &&
                ptd_thread->thread_id == early_thread_id) {
                ptd_guest_va = ptd_thread->fls_values[early_ptd_index];
                ptd_thread_found = true;
                break;
            }
        }
    }
    uint32_t ptd_allocation_bytes = 0u;
    uint32_t ptd_word_1f8 = 0u;
    uint32_t ptd_word_1fc = 0u;
    const bool ptd_heap_block_readable =
        ptd_guest_va != 0u && early_hle->process_heap != NULL &&
        stronghold_guest_heap_size(
            early_hle->process_heap, ptd_guest_va, &ptd_allocation_bytes);
    const bool ptd_word_1f8_readable =
        ptd_guest_va != 0u &&
        ptd_guest_va <= UINT32_MAX - UINT32_C(0x1FB) &&
        stronghold_guest_read32(
            memory, ptd_guest_va + UINT32_C(0x1F8), &ptd_word_1f8);
    const bool ptd_word_1fc_readable =
        ptd_guest_va != 0u &&
        ptd_guest_va <= UINT32_MAX - UINT32_C(0x1FF) &&
        stronghold_guest_read32(
            memory, ptd_guest_va + UINT32_C(0x1FC), &ptd_word_1fc);
    xsdk_log_write(
        "FULL_CLOSURE_CRT_PTD slot=%u slot_valid=%u thread_found=%u "
        "va=0x%08X heap_block=%u bytes=%u "
        "word_1F8=0x%08X/%u word_1FC=0x%08X/%u",
        (unsigned)early_ptd_index, (unsigned)ptd_slot_valid,
        (unsigned)ptd_thread_found, (unsigned)ptd_guest_va,
        (unsigned)ptd_heap_block_readable, (unsigned)ptd_allocation_bytes,
        (unsigned)ptd_word_1f8, (unsigned)ptd_word_1f8_readable,
        (unsigned)ptd_word_1fc, (unsigned)ptd_word_1fc_readable);

    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    enum { FAULT_STACK_WORDS = 16u };
    uint32_t stack[FAULT_STACK_WORDS] = {0u};
    bool stack_readable[FAULT_STACK_WORDS] = {false};
    for (size_t i = 0u; i < FAULT_STACK_WORDS; ++i) {
        const uint64_t address = (uint64_t)esp + (uint64_t)i * 4u;
        stack_readable[i] = address <= UINT32_MAX - 3u &&
            stronghold_guest_read32(
                memory, (uint32_t)address, &stack[i]);
    }
    if (cpu->eip == UINT32_C(0x0053F3E0)) {
        const uint32_t frame_arg = cpu->gpr[STRONGHOLD_X86_EBX];
        uint32_t stack_frame_arg = 0u;
        uint32_t encoded_frame_pointer = 0u;
        uint32_t security_cookie = 0u;
        uint32_t decoded_frame_pointer = 0u;
        uint32_t decoded_state = 0u;
        const bool stack_arg_readable =
            (uint64_t)esp + 0x20u <= UINT32_MAX - 3u &&
            stronghold_guest_read32(
                memory, esp + 0x20u, &stack_frame_arg);
        const bool encoded_readable =
            frame_arg <= UINT32_MAX - 8u &&
            stronghold_guest_read32(
                memory, frame_arg + 8u, &encoded_frame_pointer);
        const bool cookie_readable = stronghold_guest_read32(
            memory, UINT32_C(0x0063E8C0), &security_cookie);
        bool decoded_readable = false;
        if (encoded_readable && cookie_readable) {
            decoded_frame_pointer =
                encoded_frame_pointer ^ security_cookie;
            decoded_readable = stronghold_guest_read32(
                memory, decoded_frame_pointer, &decoded_state);
        }
        xsdk_log_write(
            "FULL_CLOSURE_EH3_ENTRY esp=0x%08X ebx_frame=0x%08X "
            "stack_arg2=0x%08X/%u esi=0x%08X encoded=0x%08X/%u "
            "cookie=0x%08X/%u decoded=0x%08X state=0x%08X/%u",
            (unsigned)esp, (unsigned)frame_arg,
            (unsigned)stack_frame_arg, (unsigned)stack_arg_readable,
            (unsigned)cpu->gpr[STRONGHOLD_X86_ESI],
            (unsigned)encoded_frame_pointer, (unsigned)encoded_readable,
            (unsigned)security_cookie, (unsigned)cookie_readable,
            (unsigned)decoded_frame_pointer, (unsigned)decoded_state,
            (unsigned)decoded_readable);
    }

    /* FS:[0], FS:[4] and FS:[8] are the x86 SEH chain head, stack base and
     * stack limit. Print them on every guest fault so a malformed registration
     * record cannot be mistaken for an ordinary call-target failure. */
    uint32_t fs_exception_head = 0u;
    uint32_t fs_stack_base = 0u;
    uint32_t fs_stack_limit = 0u;
    bool fs_exception_head_readable = false;
    bool fs_stack_base_readable = false;
    bool fs_stack_limit_readable = false;
    const uint64_t fs_base = (uint64_t)cpu->fs_base;
    if (cpu->fs_base != 0u && fs_base <= UINT32_MAX - 8u) {
        fs_exception_head_readable = stronghold_guest_read32(
            memory, (uint32_t)fs_base, &fs_exception_head);
        fs_stack_base_readable = stronghold_guest_read32(
            memory, (uint32_t)(fs_base + 4u), &fs_stack_base);
        fs_stack_limit_readable = stronghold_guest_read32(
            memory, (uint32_t)(fs_base + 8u), &fs_stack_limit);
    }
    xsdk_log_write(
        "FULL_CLOSURE_SEH_TIB fs_base=0x%08X head=0x%08X/%u "
        "stack_base=0x%08X/%u stack_limit=0x%08X/%u",
        (unsigned)cpu->fs_base,
        (unsigned)fs_exception_head, (unsigned)fs_exception_head_readable,
        (unsigned)fs_stack_base, (unsigned)fs_stack_base_readable,
        (unsigned)fs_stack_limit, (unsigned)fs_stack_limit_readable);

    xsdk_log_write(
        "FULL_CLOSURE_SEH_FS_WRITES count=%u "
        "last_eip=0x%08X last_value=0x%08X last_esp=0x%08X last_ebp=0x%08X "
        "prev_eip=0x%08X prev_value=0x%08X prev_esp=0x%08X prev_ebp=0x%08X",
        (unsigned)cpu->fs_exception_list_write_count,
        (unsigned)cpu->fs_exception_list_last_write_eip,
        (unsigned)cpu->fs_exception_list_last_write_value,
        (unsigned)cpu->fs_exception_list_last_write_esp,
        (unsigned)cpu->fs_exception_list_last_write_ebp,
        (unsigned)cpu->fs_exception_list_previous_write_eip,
        (unsigned)cpu->fs_exception_list_previous_write_value,
        (unsigned)cpu->fs_exception_list_previous_write_esp,
        (unsigned)cpu->fs_exception_list_previous_write_ebp);
    for (uint32_t i = 0u;
         i < cpu->fs_exception_list_trace_count &&
         i < STRONGHOLD_X86_FS_WRITE_TRACE_CAPACITY; ++i) {
        const StrongholdX86FsExceptionWriteTrace *const write =
            &cpu->fs_exception_list_trace[i];
        xsdk_log_write(
            "FULL_CLOSURE_SEH_FS_WRITE index=%u eip=0x%08X value=0x%08X "
            "esp=0x%08X ebp=0x%08X",
            (unsigned)i, (unsigned)write->eip, (unsigned)write->value,
            (unsigned)write->esp, (unsigned)write->ebp);
    }

    for (uint32_t i = 0u;
         i < cpu->fs_exception_list_read_trace_count &&
         i < STRONGHOLD_X86_FS_READ_TRACE_CAPACITY; ++i) {
        const StrongholdX86FsExceptionReadTrace *const read =
            &cpu->fs_exception_list_read_trace[i];
        xsdk_log_write(
            "FULL_CLOSURE_SEH_FS_READ index=%u eip=0x%08X value=0x%08X "
            "esp=0x%08X ebp=0x%08X",
            (unsigned)i, (unsigned)read->eip, (unsigned)read->value,
            (unsigned)read->esp, (unsigned)read->ebp);
    }
    for (uint32_t i = 0u;
         i < cpu->seh_registration_store_trace_count &&
         i < STRONGHOLD_X86_SEH_STORE_TRACE_CAPACITY; ++i) {
        const StrongholdX86SehRegistrationStoreTrace *const store =
            &cpu->seh_registration_store_trace[i];
        xsdk_log_write(
            "FULL_CLOSURE_SEH_RECORD_STORE index=%u eip=0x%08X "
            "address=0x%08X value=0x%08X esp=0x%08X ebp=0x%08X",
            (unsigned)i, (unsigned)store->eip, (unsigned)store->address,
            (unsigned)store->value, (unsigned)store->esp,
            (unsigned)store->ebp);
    }

    /* Snapshot the actual FS:[0] records, not just the head pointer. This
     * distinguishes a malformed chain from a registered-handler dispatch fault. */
    if (fs_exception_head_readable && fs_stack_base_readable &&
        fs_stack_limit_readable) {
        uint32_t frame_va = fs_exception_head;
        for (uint32_t index = 0u; index < 8u &&
             frame_va != STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END; ++index) {
            uint32_t next_va = 0u;
            uint32_t handler_va = 0u;
            const bool frame_in_stack =
                frame_va >= fs_stack_limit &&
                (uint64_t)frame_va + 8u <= fs_stack_base;
            const bool frame_mapped =
                stronghold_guest_memory_contains(memory, frame_va, 8u);
            const bool frame_readable = frame_mapped &&
                stronghold_guest_read32(memory, frame_va, &next_va) &&
                stronghold_guest_read32(memory, frame_va + 4u, &handler_va);
            bool handler_registered = false;
            if (frame_readable && cpu->dispatch != NULL) {
                for (size_t slot = 0u; slot < cpu->dispatch->count; ++slot) {
                    if (cpu->dispatch->entries[slot].guest_va == handler_va) {
                        handler_registered = true;
                        break;
                    }
                }
            }
            xsdk_log_write(
                "FULL_CLOSURE_SEH_CHAIN index=%u frame=0x%08X in_stack=%u "
                "mapped=%u readable=%u next=0x%08X handler=0x%08X "
                "handler_registered=%u",
                (unsigned)index, (unsigned)frame_va,
                (unsigned)frame_in_stack, (unsigned)frame_mapped,
                (unsigned)frame_readable, (unsigned)next_va,
                (unsigned)handler_va, (unsigned)handler_registered);
            if (!frame_readable || next_va == frame_va ||
                next_va == STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END)
                break;
            frame_va = next_va;
        }
    }

    StrongholdWin32SehHandlerDiagnostic seh_diagnostic = { 0 };
    if (stronghold_win32_seh_get_last_handler_diagnostic(
            &seh_diagnostic)) {
        xsdk_log_write(
            "FULL_CLOSURE_SEH_HANDLER sequence=%u handler=0x%08X "
            "record=0x%08X frame=0x%08X context=0x%08X dispatcher=0x%08X",
            (unsigned)seh_diagnostic.sequence,
            (unsigned)seh_diagnostic.handler_guest_va,
            (unsigned)seh_diagnostic.exception_record_guest_va,
            (unsigned)seh_diagnostic.establisher_frame_guest_va,
            (unsigned)seh_diagnostic.context_guest_va,
            (unsigned)seh_diagnostic.dispatcher_context_guest_va);
        xsdk_log_write(
            "FULL_CLOSURE_SEH_FRAME next=0x%08X handler_field=0x%08X "
            "cookie_or_funcinfo=0x%08X state=0x%08X range=[%d,%d) "
            "stack=[0x%08X,0x%08X) call_sp=0x%08X old_sp=0x%08X",
            (unsigned)seh_diagnostic.frame_next_guest_va,
            (unsigned)seh_diagnostic.frame_handler_field_guest_va,
            (unsigned)seh_diagnostic.frame_cookie_guest_va,
            (unsigned)seh_diagnostic.frame_state_guest_va,
            (int)seh_diagnostic.frame_minimum_offset,
            (int)seh_diagnostic.frame_maximum_offset_exclusive,
            (unsigned)seh_diagnostic.stack_limit,
            (unsigned)seh_diagnostic.stack_base,
            (unsigned)seh_diagnostic.call_sp,
            (unsigned)seh_diagnostic.old_sp);
        xsdk_log_write(
            "FULL_CLOSURE_SEH_RESULT status=%u eip=0x%08X esp=0x%08X "
            "eax=0x%08X exception=0x%08X disposition=%u "
            "sentinel=%u stack_balanced=%u",
            (unsigned)seh_diagnostic.dispatch_status,
            (unsigned)seh_diagnostic.return_eip,
            (unsigned)seh_diagnostic.return_esp,
            (unsigned)seh_diagnostic.return_eax,
            (unsigned)seh_diagnostic.exception_code,
            (unsigned)seh_diagnostic.disposition,
            (unsigned)seh_diagnostic.returned_to_sentinel,
            (unsigned)seh_diagnostic.stack_balanced);
    }

    if (cpu->dispatch_trace_total != 0u) {
        const uint32_t total = cpu->dispatch_trace_total;
        const uint32_t count =
            total < STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY
                ? total : STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
        const uint32_t first = total < STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY
            ? 0u : total % STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
        xsdk_log_write(
            "FULL_CLOSURE_DISPATCH_HISTORY total=%u count=%u depth_fault=%u",
            (unsigned)total, (unsigned)count,
            (unsigned)cpu->dispatch_fault_depth);
        for (uint32_t i = 0u; i < count; ++i) {
            const uint32_t slot =
                (first + i) % STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
            xsdk_log_write(
                "FULL_CLOSURE_DISPATCH_TRACE ordinal=%u guest_va=0x%08X "
                "esp=0x%08X->0x%08X ebp=0x%08X->0x%08X "
                "gpr_before=%08X/%08X/%08X/%08X/%08X/%08X "
                "eip_after=0x%08X eax_after=0x%08X exception=0x%08X",
                (unsigned)(total - count + i),
                (unsigned)cpu->dispatch_trace[slot],
                (unsigned)cpu->dispatch_trace_esp_before[slot],
                (unsigned)cpu->dispatch_trace_esp_after[slot],
                (unsigned)cpu->dispatch_trace_ebp_before[slot],
                (unsigned)cpu->dispatch_trace_ebp_after[slot],
                (unsigned)cpu->dispatch_trace_eax_before[slot],
                (unsigned)cpu->dispatch_trace_ecx_before[slot],
                (unsigned)cpu->dispatch_trace_edx_before[slot],
                (unsigned)cpu->dispatch_trace_ebx_before[slot],
                (unsigned)cpu->dispatch_trace_esi_before[slot],
                (unsigned)cpu->dispatch_trace_edi_before[slot],
                (unsigned)cpu->dispatch_trace_eip_after[slot],
                (unsigned)cpu->dispatch_trace_eax_after[slot],
                (unsigned)cpu->dispatch_trace_exception_after[slot]);
            const uint32_t trace_va = cpu->dispatch_trace[slot];
            if (trace_va == UINT32_C(0x00542706) ||
                trace_va == UINT32_C(0x00542A3C) ||
                trace_va == UINT32_C(0x0053F6DE) ||
                trace_va == UINT32_C(0x00540885) ||
                trace_va == UINT32_C(0x005406E5) ||
                trace_va == UINT32_C(0x005380F5) ||
                trace_va == UINT32_C(0x00539E35) ||
                trace_va == UINT32_C(0x00534974) ||
                trace_va == UINT32_C(0x0053F3C9) ||
                trace_va == UINT32_C(0x0053F384) ||
                trace_va == UINT32_C(0x0053F7A1) ||
                trace_va == UINT32_C(0x0053F6C9) ||
                trace_va == UINT32_C(0x00542644) ||
                trace_va == UINT32_C(0x005425D3) ||
                trace_va == UINT32_C(0x00539E75) ||
                (trace_va >= UINT32_C(0xF0000000) &&
                 trace_va <= UINT32_C(0xF0000FFF))) {
                xsdk_log_write(
                    "FULL_CLOSURE_DISPATCH_REGS_AFTER va=0x%08X "
                    "eax=%08X ecx=%08X edx=%08X ebx=%08X "
                    "esi=%08X edi=%08X esp=%08X ebp=%08X eip=%08X",
                    (unsigned)trace_va,
                    (unsigned)cpu->dispatch_trace_eax_after[slot],
                    (unsigned)cpu->dispatch_trace_ecx_after[slot],
                    (unsigned)cpu->dispatch_trace_edx_after[slot],
                    (unsigned)cpu->dispatch_trace_ebx_after[slot],
                    (unsigned)cpu->dispatch_trace_esi_after[slot],
                    (unsigned)cpu->dispatch_trace_edi_after[slot],
                    (unsigned)cpu->dispatch_trace_esp_after[slot],
                    (unsigned)cpu->dispatch_trace_ebp_after[slot],
                    (unsigned)cpu->dispatch_trace_eip_after[slot]);
            }
            if (trace_va == UINT32_C(0x00530960) ||
                trace_va == UINT32_C(0x00536003) ||
                trace_va == UINT32_C(0x00543195) ||
                trace_va == UINT32_C(0x00542A3C) ||
                trace_va == UINT32_C(0x00542706) ||
                trace_va == UINT32_C(0x005426E4) ||
                trace_va == UINT32_C(0x0047D010) ||
                trace_va == UINT32_C(0x00464600) ||
                trace_va == UINT32_C(0x00462F00) ||
                trace_va == UINT32_C(0x00462D30) ||
                trace_va == UINT32_C(0x004613A0) ||
                trace_va == UINT32_C(0x00535706) ||
                trace_va == UINT32_C(0x00536990) ||
                trace_va == UINT32_C(0x00536B14) ||
                trace_va == UINT32_C(0x018084D0) ||
                trace_va == UINT32_C(0xF00002F0) ||
                trace_va == UINT32_C(0x0053F3C9)) {
                const uint32_t mask =
                    cpu->dispatch_trace_stack_read_mask_before[slot];
                xsdk_log_write(
                    "FULL_CLOSURE_CALL_ABI va=0x%08X esp=0x%08X "
                    "eax=0x%08X esi=0x%08X edi=0x%08X "
                    "stack_mask=0x%02X "
                    "w0=%08X w1=%08X w2=%08X w3=%08X "
                    "w4=%08X w5=%08X w6=%08X w7=%08X",
                    (unsigned)trace_va,
                    (unsigned)cpu->dispatch_trace_esp_before[slot],
                    (unsigned)cpu->dispatch_trace_eax_before[slot],
                    (unsigned)cpu->dispatch_trace_esi_before[slot],
                    (unsigned)cpu->dispatch_trace_edi_before[slot],
                    (unsigned)mask,
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][0],
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][1],
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][2],
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][3],
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][4],
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][5],
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][6],
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][7]);
            }
            if (cpu->dispatch_trace[slot] == UINT32_C(0x0053F2E0)) {
                const uint32_t stack_mask =
                    cpu->dispatch_trace_stack_read_mask_before[slot];
                xsdk_log_write(
                    "FULL_CLOSURE_NULL_GUARD_CALL ordinal=%u "
                    "esp=0x%08X return=0x%08X/%u arg0=0x%08X/%u "
                    "arg1=0x%08X/%u",
                    (unsigned)(total - count + i),
                    (unsigned)cpu->dispatch_trace_esp_before[slot],
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][0],
                    (unsigned)((stack_mask & 1u) != 0u),
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][1],
                    (unsigned)((stack_mask & 2u) != 0u),
                    (unsigned)cpu->dispatch_trace_stack_words_before[slot][2],
                    (unsigned)((stack_mask & 4u) != 0u));
            }
            if (cpu->dispatch_trace[slot] == UINT32_C(0x018082A0)) {
                const uint32_t call_esp =
                    cpu->dispatch_trace_esp_before[slot];
                uint32_t return_va = 0u, module_va = 0u, symbol_va = 0u;
                char symbol[64] = {0};
                (void)stronghold_guest_read32(
                    memory, call_esp, &return_va);
                (void)stronghold_guest_read32(
                    memory, call_esp + 4u, &module_va);
                (void)stronghold_guest_read32(
                    memory, call_esp + 8u, &symbol_va);
                for (size_t ch = 0u; ch < sizeof(symbol) - 1u; ++ch) {
                    uint8_t value = 0u;
                    if (symbol_va > UINT32_MAX - (uint32_t)ch ||
                        !stronghold_guest_read8(
                            memory, symbol_va + (uint32_t)ch, &value))
                        break;
                    symbol[ch] = (char)value;
                    if (value == 0u)
                        break;
                }
                xsdk_log_write(
                    "FULL_CLOSURE_GETPROC_CALL ordinal=%u esp=0x%08X "
                    "return=0x%08X module=0x%08X symbol_va=0x%08X symbol=%s",
                    (unsigned)(total - count + i), (unsigned)call_esp,
                    (unsigned)return_va, (unsigned)module_va,
                    (unsigned)symbol_va, symbol);
            }
        }
    }
    if (cpu->dispatch_fault_va != 0u || cpu->dispatch_fault_depth != 0u) {
        xsdk_log_write(
            "FULL_CLOSURE_DISPATCH_FAULT target=0x%08X depth=%u",
            (unsigned)cpu->dispatch_fault_va,
            (unsigned)cpu->dispatch_fault_depth);
        const uint32_t active_count =
            cpu->dispatch_fault_depth < STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY
                ? cpu->dispatch_fault_depth
                : STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
        const uint32_t active_first =
            (cpu->dispatch_fault_depth - active_count) %
            STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
        for (uint32_t i = 0u; i < active_count; ++i) {
            const uint32_t slot =
                (active_first + i) % STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
            const uint32_t active = cpu->dispatch_active_trace[slot];
            xsdk_log_write(
                "FULL_CLOSURE_ACTIVE_CALL depth=%u guest_va=0x%08X",
                (unsigned)(cpu->dispatch_fault_depth - active_count + i),
                (unsigned)active);
        }
    }
    const StrongholdWin32HleHeapDiagnostics *const heap_diag =
        &bootstrap->runtime.context.heap_diagnostics;
    xsdk_log_write(
        "FULL_CLOSURE_HEAP_CREATE flags=0x%08X initial=%u maximum=%u result=0x%08X failure=%u "
        "process_handle=0x%08X process_base=0x%08X process_size=%u process_blocks=%u/%u private_heaps=%u",
        (unsigned)heap_diag->create_flags,
        (unsigned)heap_diag->create_initial_size,
        (unsigned)heap_diag->create_maximum_size,
        (unsigned)heap_diag->create_result,
        (unsigned)heap_diag->create_failure,
        (unsigned)heap_diag->create_process_heap_handle,
        (unsigned)heap_diag->create_process_heap_base,
        (unsigned)heap_diag->create_process_heap_size,
        (unsigned)heap_diag->create_process_heap_blocks,
        (unsigned)heap_diag->create_process_heap_capacity,
        (unsigned)heap_diag->create_private_heap_count);
    xsdk_log_write(
        "FULL_CLOSURE_HEAP_ALLOC handle=0x%08X flags=0x%08X size=%u result=0x%08X failure=%u "
        "arena_base=0x%08X arena_size=%u blocks=%u/%u",
        (unsigned)heap_diag->alloc_heap_handle,
        (unsigned)heap_diag->alloc_flags,
        (unsigned)heap_diag->alloc_size,
        (unsigned)heap_diag->alloc_result,
        (unsigned)heap_diag->alloc_failure,
        (unsigned)heap_diag->alloc_heap_base,
        (unsigned)heap_diag->alloc_heap_size,
        (unsigned)heap_diag->alloc_heap_blocks,
        (unsigned)heap_diag->alloc_heap_capacity);
    const StrongholdWin32HleContext *const hle = &bootstrap->runtime.context;
    xsdk_log_write(
        "FULL_CLOSURE_HLE_STATE thread_id=%u last_error_global=%u "
        "process_heap_handle=0x%08X",
        (unsigned)(cpu->thread_id == 0u ? 1u : cpu->thread_id),
        (unsigned)hle->last_error, (unsigned)hle->process_heap_handle);
    uint32_t crt_lock_initialized = 0u;
    uint32_t lowio_descriptor_count = 0u;
    uint32_t lowio_table_nonzero = 0u;
    uint32_t lowio_table_first = 0u;
    const bool crt_lock_initialized_read = stronghold_guest_read32(
        memory, UINT32_C(0x01641A40), &crt_lock_initialized);
    const bool lowio_descriptor_count_read = stronghold_guest_read32(
        memory, UINT32_C(0x016420C8), &lowio_descriptor_count);
    for (uint32_t slot = 0u; slot < 64u; ++slot) {
        uint32_t table_va = 0u;
        if (stronghold_guest_read32(
                memory, UINT32_C(0x016420E0) + slot * 4u, &table_va) &&
            table_va != 0u) {
            ++lowio_table_nonzero;
            if (lowio_table_first == 0u)
                lowio_table_first = table_va;
        }
    }
    xsdk_log_write(
        "FULL_CLOSURE_CRT_LOWIO lock_initialized=0x%08X/%u "
        "descriptor_count=0x%08X/%u table_nonzero=%u first_table=0x%08X",
        (unsigned)crt_lock_initialized,
        (unsigned)crt_lock_initialized_read,
        (unsigned)lowio_descriptor_count,
        (unsigned)lowio_descriptor_count_read,
        (unsigned)lowio_table_nonzero, (unsigned)lowio_table_first);
    log_full_closure_heap_state(
        "process", hle->process_heap_handle, hle->process_heap);
    uint32_t tls_allocated = 0u;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_TLS_SLOTS; ++i) {
        if (hle->tls_used[i])
            ++tls_allocated;
    }
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_TLS_THREADS; ++i) {
        const StrongholdWin32HleTlsThread *const thread = &hle->tls_threads[i];
        if (thread->active &&
            thread->thread_id == (cpu->thread_id == 0u ? 1u : cpu->thread_id)) {
            xsdk_log_write(
                "FULL_CLOSURE_TLS_THREAD id=%u last_error=%u",
                (unsigned)thread->thread_id, (unsigned)thread->last_error);
        }
    }
    xsdk_log_write(
        "FULL_CLOSURE_TLS_STATE allocated_slots=%u",
        (unsigned)tls_allocated);
    const StrongholdWin32HleTlsDiagnostics *const tls_diag =
        &hle->tls_diagnostics;
    xsdk_log_write(
        "FULL_CLOSURE_TLS_API alloc_calls=%u alloc_result=0x%08X "
        "alloc_eip=0x%08X alloc_esp=0x%08X alloc_return=0x%08X "
        "get_calls=%u get_index=%u get_valid=%u get_value=0x%08X get_error=%u "
        "set_calls=%u set_index=%u set_value=0x%08X set_result=%u",
        (unsigned)tls_diag->alloc_calls,
        (unsigned)tls_diag->alloc_last_result,
        (unsigned)tls_diag->alloc_entry_eip,
        (unsigned)tls_diag->alloc_entry_esp,
        (unsigned)tls_diag->alloc_return_address,
        (unsigned)tls_diag->get_calls,
        (unsigned)tls_diag->get_last_index,
        (unsigned)tls_diag->get_last_valid,
        (unsigned)tls_diag->get_last_value,
        (unsigned)tls_diag->get_last_error,
        (unsigned)tls_diag->set_calls,
        (unsigned)tls_diag->set_last_index,
        (unsigned)tls_diag->set_last_value,
        (unsigned)tls_diag->set_last_result);
    const StrongholdWin32HleProcAddressDiagnostics *const proc_diag =
        &hle->proc_address_diagnostics;
    xsdk_log_write(
        "FULL_CLOSURE_GETPROC calls=%u module=0x%08X by_ordinal=%u "
        "ordinal=%u symbol=%s result=0x%08X entry_esp=0x%08X "
        "return=0x%08X raw_module=0x%08X raw_symbol=0x%08X failure_stage=%u "
        "fls_alloc_calls=%u fls_alloc_found=%u fls_alloc_result=0x%08X",
        (unsigned)proc_diag->calls, (unsigned)proc_diag->module_handle,
        (unsigned)proc_diag->by_ordinal, (unsigned)proc_diag->ordinal,
        proc_diag->symbol, (unsigned)proc_diag->result,
        (unsigned)proc_diag->entry_esp, (unsigned)proc_diag->return_address,
        (unsigned)proc_diag->raw_module_argument,
        (unsigned)proc_diag->raw_symbol_argument,
        (unsigned)proc_diag->failure_stage,
        (unsigned)proc_diag->fls_alloc_lookup_calls,
        (unsigned)proc_diag->fls_alloc_lookup_found,
        (unsigned)proc_diag->fls_alloc_lookup_result);
    const StrongholdWin32HleCriticalSectionDiagnostics *const cs_diag =
        &hle->critical_section_diagnostics;
    xsdk_log_write(
        "FULL_CLOSURE_CS_INIT calls=%u successes=%u failures=%u "
        "plain_calls=%u spin_calls=%u last_address=0x%08X last_spin=%u "
        "last_failure_reason=%u active=%u peak=%u",
        (unsigned)cs_diag->initialize_calls,
        (unsigned)cs_diag->initialize_successes,
        (unsigned)cs_diag->initialize_failures,
        (unsigned)cs_diag->initialize_plain_calls,
        (unsigned)cs_diag->initialize_spin_count_calls,
        (unsigned)cs_diag->last_guest_address,
        (unsigned)cs_diag->last_spin_count,
        (unsigned)cs_diag->last_failure_reason,
        (unsigned)cs_diag->active_slots,
        (unsigned)cs_diag->peak_active_slots);
    xsdk_log_write(
        "FULL_CLOSURE_CS_LEAVE calls=%u failures=%u address=0x%08X "
        "thread=%u slot_found=%u owner=%u recursion=%u "
        "ignored_zeroed_lowio=%u failure_reason=%u",
        (unsigned)cs_diag->leave_calls,
        (unsigned)cs_diag->leave_failures,
        (unsigned)cs_diag->leave_last_guest_address,
        (unsigned)cs_diag->leave_last_thread_id,
        (unsigned)cs_diag->leave_last_slot_found,
        (unsigned)cs_diag->leave_last_owner_thread_id,
        (unsigned)cs_diag->leave_last_recursion_count,
        (unsigned)cs_diag->leave_uninitialized_lowio_ignored,
        (unsigned)cs_diag->leave_last_failure_reason);
    xsdk_log_write(
        "FULL_CLOSURE_CS_LEAVE_MEMORY mask=0x%02X "
        "w0=0x%08X w1=0x%08X w2=0x%08X w3=0x%08X w4=0x%08X w5=0x%08X",
        (unsigned)cs_diag->leave_last_memory_read_mask,
        (unsigned)cs_diag->leave_last_memory_words[0],
        (unsigned)cs_diag->leave_last_memory_words[1],
        (unsigned)cs_diag->leave_last_memory_words[2],
        (unsigned)cs_diag->leave_last_memory_words[3],
        (unsigned)cs_diag->leave_last_memory_words[4],
        (unsigned)cs_diag->leave_last_memory_words[5]);
    xsdk_log_write(
        "FULL_CLOSURE_CS_DELETE calls=%u failures=%u address=0x%08X "
        "slot_found=%u owner=%u recursion=%u failure_reason=%u",
        (unsigned)cs_diag->delete_calls,
        (unsigned)cs_diag->delete_failures,
        (unsigned)cs_diag->delete_last_guest_address,
        (unsigned)cs_diag->delete_last_slot_found,
        (unsigned)cs_diag->delete_last_owner_thread_id,
        (unsigned)cs_diag->delete_last_recursion_count,
        (unsigned)cs_diag->delete_last_failure_reason);
    const uint32_t cs_init_address_count =
        cs_diag->initialize_calls < 32u ? cs_diag->initialize_calls : 32u;
    for (uint32_t i = 0u; i < cs_init_address_count; ++i) {
        xsdk_log_write(
            "FULL_CLOSURE_CS_INIT_ADDR index=%u address=0x%08X",
            (unsigned)i,
            (unsigned)cs_diag->initialize_guest_addresses[i]);
    }
    xsdk_log_write(
        "FULL_CLOSURE_GETPROC_CS_API calls=%u found=%u",
        (unsigned)proc_diag->initialize_critical_section_and_spin_count_calls,
        (unsigned)proc_diag->initialize_critical_section_and_spin_count_found);
    uint32_t ptd_tls_index = UINT32_MAX;
    uint32_t api_tls_index = UINT32_MAX;
    const bool ptd_tls_index_read =
        stronghold_guest_read32(memory, UINT32_C(0x0063F2E0), &ptd_tls_index);
    const bool api_tls_index_read =
        stronghold_guest_read32(memory, UINT32_C(0x0063F2E4), &api_tls_index);
    xsdk_log_write(
        "FULL_CLOSURE_TLS_GUEST_GLOBAL ptd_index=0x%08X readable=%u "
        "api_cache_index=0x%08X readable=%u",
        (unsigned)ptd_tls_index, (unsigned)ptd_tls_index_read,
        (unsigned)api_tls_index, (unsigned)api_tls_index_read);
    const uint32_t fault_thread_id =
        cpu->thread_id == 0u ? 1u : cpu->thread_id;
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_TLS_SLOTS && i < 16u; ++i) {
        if (!hle->tls_used[i])
            continue;
        uint32_t value = 0u;
        uint32_t last_error = 0u;
        bool thread_found = false;
        for (size_t j = 0u; j < STRONGHOLD_WIN32_HLE_TLS_THREADS; ++j) {
            const StrongholdWin32HleTlsThread *const thread = &hle->tls_threads[j];
            if (thread->active && thread->thread_id == fault_thread_id) {
                value = thread->values[i];
                last_error = thread->last_error;
                thread_found = true;
                break;
            }
        }
        xsdk_log_write(
            "FULL_CLOSURE_TLS_SLOT index=%u used=1 thread_found=%u "
            "value=0x%08X thread_last_error=%u",
            (unsigned)i, (unsigned)thread_found, (unsigned)value,
            (unsigned)last_error);
    }
    for (size_t i = 0u; i < STRONGHOLD_WIN32_HLE_MAX_PRIVATE_HEAPS; ++i) {
        const StrongholdWin32HlePrivateHeap *const slot = &hle->private_heaps[i];
        xsdk_log_write(
            "FULL_CLOSURE_PRIVATE_HEAP slot=%u active=%u handle=0x%08X "
            "arena=0x%08X size=%u",
            (unsigned)i, (unsigned)slot->active, (unsigned)slot->handle,
            (unsigned)slot->arena_address, (unsigned)slot->arena_size);
        if (slot->active)
            log_full_closure_heap_state(
                "private", slot->handle, &slot->heap);
    }
    xsdk_log_write(
        "FULL_CLOSURE_FAULT_CONTEXT eip=0x%08X esp=0x%08X eax=0x%08X "
        "ebx=0x%08X ecx=0x%08X edx=0x%08X esi=0x%08X edi=0x%08X ebp=0x%08X",
        (unsigned)cpu->eip, (unsigned)esp,
        (unsigned)cpu->gpr[STRONGHOLD_X86_EAX],
        (unsigned)cpu->gpr[STRONGHOLD_X86_EBX],
        (unsigned)cpu->gpr[STRONGHOLD_X86_ECX],
        (unsigned)cpu->gpr[STRONGHOLD_X86_EDX],
        (unsigned)cpu->gpr[STRONGHOLD_X86_ESI],
        (unsigned)cpu->gpr[STRONGHOLD_X86_EDI],
        (unsigned)cpu->gpr[STRONGHOLD_X86_EBP]);
    {
        const uint32_t total = cpu->dispatch_trace_total;
        const uint32_t count = total < STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY
            ? total : STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
        const uint32_t first = total < STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY
            ? 0u : total % STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
        for (uint32_t i = 0u; i < count; ++i) {
            const uint32_t slot =
                (first + i) % STRONGHOLD_X86_DISPATCH_TRACE_CAPACITY;
            xsdk_log_write(
                "FULL_CLOSURE_FAULT_DISPATCH_REGS ordinal=%u va=0x%08X "
                "esi=%08X->%08X edi=%08X->%08X ebx=%08X->%08X "
                "esp=%08X->%08X eip_after=%08X exception=%08X",
                (unsigned)(total - count + i),
                (unsigned)cpu->dispatch_trace[slot],
                (unsigned)cpu->dispatch_trace_esi_before[slot],
                (unsigned)cpu->dispatch_trace_esi_after[slot],
                (unsigned)cpu->dispatch_trace_edi_before[slot],
                (unsigned)cpu->dispatch_trace_edi_after[slot],
                (unsigned)cpu->dispatch_trace_ebx_before[slot],
                (unsigned)cpu->dispatch_trace_ebx_after[slot],
                (unsigned)cpu->dispatch_trace_esp_before[slot],
                (unsigned)cpu->dispatch_trace_esp_after[slot],
                (unsigned)cpu->dispatch_trace_eip_after[slot],
                (unsigned)cpu->dispatch_trace_exception_after[slot]);
        }
    }
    /* Re-run Xenia with the exact caller-frame probe for the invalid CRT output pointer. */
    if (cpu->eip == UINT32_C(0x00542C4B)) {
        uint32_t caller_ebp = 0u;
        uint32_t parent_ebp = 0u;
        uint32_t caller_args[6] = {0u, 0u, 0u, 0u, 0u, 0u};
        uint32_t parent_args[6] = {0u, 0u, 0u, 0u, 0u, 0u};
        uint32_t caller_args_mask = 0u;
        uint32_t parent_args_mask = 0u;
        uint32_t fs_head = 0u;
        const bool caller_ebp_read =
            stronghold_guest_read32(memory, cpu->ebp, &caller_ebp);
        const bool parent_ebp_read = caller_ebp_read &&
            stronghold_guest_read32(memory, caller_ebp, &parent_ebp);
        if (caller_ebp_read) {
            for (uint32_t arg_index = 0u; arg_index < 6u; ++arg_index) {
                const uint64_t arg_va = (uint64_t)caller_ebp + 8u +
                    (uint64_t)arg_index * sizeof(uint32_t);
                if (arg_va <= UINT32_MAX - 3u &&
                    stronghold_guest_read32(
                        memory, (uint32_t)arg_va, &caller_args[arg_index])) {
                    caller_args_mask |= UINT32_C(1) << arg_index;
                }
            }
        }
        if (parent_ebp_read) {
            for (uint32_t arg_index = 0u; arg_index < 6u; ++arg_index) {
                const uint64_t arg_va = (uint64_t)parent_ebp + 8u +
                    (uint64_t)arg_index * sizeof(uint32_t);
                if (arg_va <= UINT32_MAX - 3u &&
                    stronghold_guest_read32(
                        memory, (uint32_t)arg_va, &parent_args[arg_index])) {
                    parent_args_mask |= UINT32_C(1) << arg_index;
                }
            }
        }
        const bool fs_head_read =
            stronghold_guest_read32(memory, UINT32_C(0x00001000), &fs_head);
        xsdk_log_write(
            "FULL_CLOSURE_FAULT_542C4B_CONTEXT eax=0x%08X ecx=0x%08X "
            "esi=0x%08X edi=0x%08X esp=0x%08X ebp=0x%08X "
            "saved_ebp=0x%08X/%u args_mask=0x%02X "
            "arg1=0x%08X arg2=0x%08X arg3=0x%08X "
            "arg4=0x%08X arg5=0x%08X arg6=0x%08X "
            "parent_ebp=0x%08X/%u parent_mask=0x%02X "
            "parent_arg1=0x%08X parent_arg2=0x%08X parent_arg3=0x%08X "
            "parent_arg4=0x%08X parent_arg5=0x%08X parent_arg6=0x%08X "
            "fs_head=0x%08X/%u",
            (unsigned)cpu->eax, (unsigned)cpu->ecx,
            (unsigned)cpu->esi, (unsigned)cpu->edi,
            (unsigned)cpu->esp, (unsigned)cpu->ebp,
            (unsigned)caller_ebp, (unsigned)caller_ebp_read,
            (unsigned)caller_args_mask,
            (unsigned)caller_args[0], (unsigned)caller_args[1],
            (unsigned)caller_args[2], (unsigned)caller_args[3],
            (unsigned)caller_args[4], (unsigned)caller_args[5],
            (unsigned)parent_ebp, (unsigned)parent_ebp_read,
            (unsigned)parent_args_mask,
            (unsigned)parent_args[0], (unsigned)parent_args[1],
            (unsigned)parent_args[2], (unsigned)parent_args[3],
            (unsigned)parent_args[4], (unsigned)parent_args[5],
            (unsigned)fs_head, (unsigned)fs_head_read);
    }
    xsdk_log_write(
        "FULL_CLOSURE_FAULT_STACK w0=0x%08X/%u w1=0x%08X/%u "
        "w2=0x%08X/%u w3=0x%08X/%u w4=0x%08X/%u w5=0x%08X/%u "
        "w6=0x%08X/%u w7=0x%08X/%u w8=0x%08X/%u w9=0x%08X/%u "
        "w10=0x%08X/%u w11=0x%08X/%u w12=0x%08X/%u w13=0x%08X/%u "
        "w14=0x%08X/%u w15=0x%08X/%u",
        (unsigned)stack[0], (unsigned)stack_readable[0],
        (unsigned)stack[1], (unsigned)stack_readable[1],
        (unsigned)stack[2], (unsigned)stack_readable[2],
        (unsigned)stack[3], (unsigned)stack_readable[3],
        (unsigned)stack[4], (unsigned)stack_readable[4],
        (unsigned)stack[5], (unsigned)stack_readable[5],
        (unsigned)stack[6], (unsigned)stack_readable[6],
        (unsigned)stack[7], (unsigned)stack_readable[7],
        (unsigned)stack[8], (unsigned)stack_readable[8],
        (unsigned)stack[9], (unsigned)stack_readable[9],
        (unsigned)stack[10], (unsigned)stack_readable[10],
        (unsigned)stack[11], (unsigned)stack_readable[11],
        (unsigned)stack[12], (unsigned)stack_readable[12],
        (unsigned)stack[13], (unsigned)stack_readable[13],
        (unsigned)stack[14], (unsigned)stack_readable[14],
        (unsigned)stack[15], (unsigned)stack_readable[15]);

    /* Use the actual establisher frame captured by the SEH dispatcher. The
     * caller's EBX is not the handler frame and must never be used to decode
     * the frame's cookie-protected scope-table pointer. */
    if (seh_diagnostic.sequence != 0u &&
        seh_diagnostic.handler_guest_va == UINT32_C(0x0053F3E0)) {
        xsdk_log_write(
            "FULL_CLOSURE_EH3_CALL_DIAG sequence=%u dispatch_status=%u "
            "frame=0x%08X handler=0x%08X exception_record=0x%08X "
            "context=0x%08X dispatcher=0x%08X stack=[0x%08X,0x%08X] "
            "old_sp=0x%08X call_sp=0x%08X frame_range=[%d,%d) "
            "frame_words=[next=0x%08X handler=0x%08X cookie=0x%08X state=0x%08X] "
            "fault_eip=0x%08X fault_esp=0x%08X exception=0x%08X",
            (unsigned)seh_diagnostic.sequence,
            (unsigned)seh_diagnostic.dispatch_status,
            (unsigned)seh_diagnostic.establisher_frame_guest_va,
            (unsigned)seh_diagnostic.handler_guest_va,
            (unsigned)seh_diagnostic.exception_record_guest_va,
            (unsigned)seh_diagnostic.context_guest_va,
            (unsigned)seh_diagnostic.dispatcher_context_guest_va,
            (unsigned)seh_diagnostic.stack_limit,
            (unsigned)seh_diagnostic.stack_base,
            (unsigned)seh_diagnostic.old_sp,
            (unsigned)seh_diagnostic.call_sp,
            (int)seh_diagnostic.frame_minimum_offset,
            (int)seh_diagnostic.frame_maximum_offset_exclusive,
            (unsigned)seh_diagnostic.frame_next_guest_va,
            (unsigned)seh_diagnostic.frame_handler_field_guest_va,
            (unsigned)seh_diagnostic.frame_cookie_guest_va,
            (unsigned)seh_diagnostic.frame_state_guest_va,
            (unsigned)seh_diagnostic.fault_eip,
            (unsigned)seh_diagnostic.fault_esp,
            (unsigned)seh_diagnostic.exception_code);
        const uint32_t frame = seh_diagnostic.establisher_frame_guest_va;
        const uint32_t encoded_scope = seh_diagnostic.frame_cookie_guest_va;
        uint32_t security_cookie = 0u;
        uint32_t scope_word0 = 0u, scope_word1 = 0u;
        uint32_t scope_word2 = 0u, scope_word3 = 0u;
        const bool cookie_read = stronghold_guest_read32(
            memory, UINT32_C(0x0063E8C0), &security_cookie);
        const uint32_t decoded_scope = cookie_read
            ? encoded_scope ^ security_cookie : 0u;
        const bool scope_read0 = cookie_read &&
            stronghold_guest_read32(memory, decoded_scope, &scope_word0);
        const bool scope_read1 = cookie_read && decoded_scope <= UINT32_MAX - 4u &&
            stronghold_guest_read32(memory, decoded_scope + 4u, &scope_word1);
        const bool scope_read2 = cookie_read && decoded_scope <= UINT32_MAX - 8u &&
            stronghold_guest_read32(memory, decoded_scope + 8u, &scope_word2);
        const bool scope_read3 = cookie_read && decoded_scope <= UINT32_MAX - 12u &&
            stronghold_guest_read32(memory, decoded_scope + 12u, &scope_word3);
        xsdk_log_write(
            "FULL_CLOSURE_EH3_FRAME_DIAG frame=0x%08X encoded_scope=0x%08X "
            "cookie=0x%08X cookie_read=%u decoded_scope=0x%08X state=0x%08X "
            "scope=[0x%08X/%u,0x%08X/%u,0x%08X/%u,0x%08X/%u]",
            (unsigned)frame, (unsigned)encoded_scope,
            (unsigned)security_cookie, (unsigned)cookie_read,
            (unsigned)decoded_scope,
            (unsigned)seh_diagnostic.frame_state_guest_va,
            (unsigned)scope_word0, (unsigned)scope_read0,
            (unsigned)scope_word1, (unsigned)scope_read1,
            (unsigned)scope_word2, (unsigned)scope_read2,
            (unsigned)scope_word3, (unsigned)scope_read3);
        xsdk_log_write(
            "FULL_CLOSURE_SEH_HANDLER_FAULT eip=0x%08X esp=0x%08X "
            "eax=0x%08X ebx=0x%08X ecx=0x%08X edx=0x%08X "
            "esi=0x%08X edi=0x%08X ebp=0x%08X exception=0x%08X",
            (unsigned)seh_diagnostic.fault_eip,
            (unsigned)seh_diagnostic.fault_esp,
            (unsigned)seh_diagnostic.fault_eax,
            (unsigned)seh_diagnostic.fault_ebx,
            (unsigned)seh_diagnostic.fault_ecx,
            (unsigned)seh_diagnostic.fault_edx,
            (unsigned)seh_diagnostic.fault_esi,
            (unsigned)seh_diagnostic.fault_edi,
            (unsigned)seh_diagnostic.fault_ebp,
            (unsigned)seh_diagnostic.exception_code);
    }
    if (cpu->eip == UINT32_C(0x018181D0)) {
        log_full_closure_guest_ascii("MessageBoxA.lpText", memory, stack[2]);
        log_full_closure_guest_ascii("MessageBoxA.lpCaption", memory, stack[3]);
    }
}

static uint32_t runtime_full_closure_guest_worker(void *user)
{
    StrongholdPe32Bootstrap *const bootstrap =
        (StrongholdPe32Bootstrap *)user;
    if (bootstrap == NULL)
        return (uint32_t)STATUS_INVALID_PARAMETER;

    for (;;) {
        if (__atomic_load_n(
                &runtime_full_closure_frame_bridge.shutting_down,
                __ATOMIC_ACQUIRE) != 0u)
            break;

        const uint32_t pre_eip = bootstrap->cpu.eip;
        const uint32_t pre_esp =
            bootstrap->cpu.gpr[STRONGHOLD_X86_ESP];
        const uint32_t pre_ebp =
            bootstrap->cpu.gpr[STRONGHOLD_X86_EBP];
        const uint32_t pre_fs = bootstrap->cpu.fs_base;
        const StrongholdPe32BootstrapStatus status =
            stronghold_pe32_bootstrap_step(bootstrap);
        const uint32_t dispatches = __atomic_add_fetch(
            &runtime_full_closure_dispatch_count, 1u, __ATOMIC_RELAXED);
        if (dispatches <= 16u) {
            xsdk_log_write(
                "FULL_CLOSURE_DISPATCH_STEP n=%u pre_eip=0x%08X "
                "pre_esp=0x%08X pre_ebp=0x%08X fs=0x%08X "
                "post_eip=0x%08X post_esp=0x%08X post_ebp=0x%08X "
                "status=%u exception=0x%08X",
                (unsigned)dispatches, (unsigned)pre_eip,
                (unsigned)pre_esp, (unsigned)pre_ebp, (unsigned)pre_fs,
                (unsigned)bootstrap->cpu.eip,
                (unsigned)bootstrap->cpu.gpr[STRONGHOLD_X86_ESP],
                (unsigned)bootstrap->cpu.gpr[STRONGHOLD_X86_EBP],
                (unsigned)status,
                (unsigned)bootstrap->cpu.exception_code);
        }

        if (status == STRONGHOLD_PE32_BOOTSTRAP_PROCESS_EXITED) {
            __atomic_store_n(
                &runtime_full_closure_process_exited, 1u, __ATOMIC_RELEASE);
            /* Capture guest TLS, imports and SEH state before the worker exits. */
            log_full_closure_guest_context(bootstrap, "PROCESS_EXIT");
            xsdk_log_write(
                "FULL_CLOSURE_GUEST=PROCESS_EXITED dispatches=%u code=0x%08X",
                (unsigned)dispatches,
                (unsigned)bootstrap->runtime.context.process_exit_code);
            return bootstrap->runtime.context.process_exit_code;
        }
        if (status != STRONGHOLD_PE32_BOOTSTRAP_OK) {
            __atomic_store_n(
                &runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
            log_full_closure_guest_context(bootstrap, "FAULT");
            xsdk_log_write(
                "FULL_CLOSURE_GUEST=FAULT status=%u dispatches=%u eip=0x%08X "
                "esp=0x%08X exc=0x%08X",
                (unsigned)status,
                (unsigned)dispatches,
                (unsigned)bootstrap->cpu.eip,
                (unsigned)bootstrap->cpu.esp,
                (unsigned)bootstrap->cpu.exception_code);
            return (uint32_t)STATUS_UNSUCCESSFUL;
        }

        if ((dispatches & UINT32_C(0x3FFF)) == 0u) {
            __atomic_store_n(
                &runtime_full_closure_last_heartbeat,
                dispatches, __ATOMIC_RELEASE);
            xsdk_log_write(
                "FULL_CLOSURE_GUEST=HEARTBEAT dispatches=%u eip=0x%08X",
                (unsigned)dispatches, (unsigned)bootstrap->cpu.eip);
        }
    }

    return (uint32_t)STATUS_SUCCESS;
}

static bool pump_experimental_full_closure_pe_boot(void)
{
    if (!runtime_full_closure_bootstrap_ready)
        return false;
    return __atomic_load_n(
        &runtime_full_closure_faulted, __ATOMIC_ACQUIRE) == 0u;
}

static void close_experimental_full_closure_pe_boot(void)
{
    if (!runtime_full_closure_bootstrap_initialized)
        return;

    __atomic_store_n(
        &runtime_full_closure_frame_bridge.shutting_down, 1u, __ATOMIC_RELEASE);
    stronghold_win32_hle_request_user32_quit(
        &runtime_full_closure_bootstrap.runtime.context, 0u);
    if (runtime_full_closure_frame_bridge.frame_consumed_event != 0u)
        (void)NtSetEvent(
            runtime_full_closure_frame_bridge.frame_consumed_event, NULL);

    if (runtime_full_closure_guest_thread_started) {
        static const int64_t join_timeout_100ns = -50000000; /* five seconds */
        const NTSTATUS wait_status = NtWaitForSingleObjectEx(
            runtime_full_closure_guest_thread, USER_MODE, 0u,
            &join_timeout_100ns);
        if (!NT_SUCCESS(wait_status)) {
            xsdk_log_write(
                "FULL_CLOSURE_GUEST=STOP_TIMEOUT status=0x%08X; "
                "bootstrap and event objects intentionally retained",
                (unsigned)wait_status);
            return;
        }
        (void)NtClose(runtime_full_closure_guest_thread);
        runtime_full_closure_guest_thread = 0u;
        runtime_full_closure_guest_thread_started = false;
    }

    stronghold_ddraw_hle_set_present(
        &runtime_full_closure_bootstrap.runtime.context, NULL, NULL);
    stronghold_win32_hle_set_yield(
        &runtime_full_closure_bootstrap.runtime.context, NULL, NULL);
    if (runtime_full_closure_frame_bridge.frame_consumed_event != 0u)
        (void)NtClose(
            runtime_full_closure_frame_bridge.frame_consumed_event);
    if (runtime_full_closure_frame_bridge.frame_ready_event != 0u)
        (void)NtClose(runtime_full_closure_frame_bridge.frame_ready_event);
    memset(&runtime_full_closure_frame_bridge, 0,
           sizeof(runtime_full_closure_frame_bridge));

    stronghold_pe32_bootstrap_destroy(&runtime_full_closure_bootstrap);
    runtime_full_closure_bootstrap_initialized = false;
    runtime_full_closure_bootstrap_ready = false;
    xsdk_log_write(
        "FULL_CLOSURE_GUEST=STOPPED logic_thread=dedicated dispatches=%u",
        (unsigned)__atomic_load_n(
            &runtime_full_closure_dispatch_count, __ATOMIC_ACQUIRE));
}
#endif

static bool load_russian_text_runtime(void)
{
    size_t tex_bytes = 0u;
    uint8_t *const tex_data = stronghold_platform_read_file(
        "game:/GameData/sh.tex", 1024u * 1024u, &tex_bytes);
    if (tex_data != NULL &&
        !stronghold_locale_open_owned(&runtime_ru_locale, tex_data, tex_bytes))
        free(tex_data);

    size_t mlb_bytes = 0u;
    uint8_t *const mlb_data = stronghold_platform_read_file(
        "game:/GameData/stronghold.mlb", 1024u * 1024u, &mlb_bytes);
    if (mlb_data != NULL &&
        !stronghold_mission_text_open_owned(
            &runtime_ru_missions, mlb_data, mlb_bytes))
        free(mlb_data);

    uint32_t menu_bound = 0u;
    size_t menu_used = 0u;
    if (runtime_ru_locale.open) {
        static const StrongholdMainMenuItem preview_items[] = {
            STRONGHOLD_MAIN_MENU_EXIT,
            STRONGHOLD_MAIN_MENU_CREDITS,
            STRONGHOLD_MAIN_MENU_TUTORIAL,
            STRONGHOLD_MAIN_MENU_COMBAT,
            STRONGHOLD_MAIN_MENU_ECONOMY
        };
        runtime_ru_menu_line[0] = '\0';
        const int prefix = snprintf(
            runtime_ru_menu_line, sizeof(runtime_ru_menu_line), "МЕНЮ:");
        if (prefix > 0 && (size_t)prefix < sizeof(runtime_ru_menu_line))
            menu_used = (size_t)prefix;
        for (size_t i = 0u;
             i < sizeof(preview_items) / sizeof(preview_items[0]); ++i) {
            char label[48];
            if (!stronghold_main_menu_text_get_utf8(
                    &runtime_ru_locale, preview_items[i],
                    label, sizeof(label), NULL))
                continue;
            const int written = snprintf(
                runtime_ru_menu_line + menu_used,
                sizeof(runtime_ru_menu_line) - menu_used,
                "%s%s", menu_bound == 0u ? " " : "  |  ", label);
            if (written <= 0 ||
                (size_t)written >= sizeof(runtime_ru_menu_line) - menu_used)
                break;
            menu_used += (size_t)written;
            ++menu_bound;
        }
        if (menu_bound == 0u)
            (void)snprintf(runtime_ru_menu_line,
                           sizeof(runtime_ru_menu_line),
                           "РУССКОЕ МЕНЮ: ключи не найдены");
    }

    uint32_t mission_index = 0u;
    if (runtime_ru_missions.open &&
        stronghold_mission_text_first_nonempty_record(
            &runtime_ru_missions, &mission_index)) {
        char preview[96];
        if (stronghold_mission_text_get_utf8(
                &runtime_ru_missions, mission_index,
                preview, sizeof(preview), NULL)) {
            (void)snprintf(runtime_ru_mission_line,
                           sizeof(runtime_ru_mission_line),
                           "МИССИЯ 1: %s", preview);
        }
    }

    if (runtime_ru_locale.open) {
        char brief[192];
        if (stronghold_campaign_text_get_utf8(
                &runtime_ru_locale,
                STRONGHOLD_CAMPAIGN_MILITARY,
                1u,
                STRONGHOLD_CAMPAIGN_TEXT_BRIEF,
                0u,
                brief,
                sizeof(brief),
                NULL)) {
            (void)snprintf(runtime_ru_mission_line,
                           sizeof(runtime_ru_mission_line),
                           "МИССИЯ 1: %s", brief);
        }
        char hint[192];
        if (stronghold_campaign_text_get_utf8(
                &runtime_ru_locale,
                STRONGHOLD_CAMPAIGN_MILITARY,
                1u,
                STRONGHOLD_CAMPAIGN_TEXT_HINTS,
                0u,
                hint,
                sizeof(hint),
                NULL)) {
            (void)snprintf(runtime_ru_mission_hint_line,
                           sizeof(runtime_ru_mission_hint_line),
                           "ПОДСКАЗКА 1: %s", hint);
        }
    }

    xsdk_log_write(
        "RU_TEX_RUNTIME=%s records=%u cyrillic=%u menu_keys=%u/5",
        runtime_ru_locale.open ? "READY" : "UNAVAILABLE",
        (unsigned)stronghold_locale_record_count(&runtime_ru_locale),
        (unsigned)stronghold_locale_cyrillic_record_count(&runtime_ru_locale),
        (unsigned)menu_bound);
    xsdk_log_write(
        "RU_MLB_RUNTIME=%s records=%u cyrillic=%u sample=%s",
        runtime_ru_missions.open ? "READY" : "UNAVAILABLE",
        (unsigned)stronghold_mission_text_record_count(&runtime_ru_missions),
        (unsigned)stronghold_mission_text_cyrillic_record_count(&runtime_ru_missions),
        runtime_ru_mission_line);
    return runtime_ru_locale.open || runtime_ru_missions.open;
}

static void close_russian_text_runtime(void)
{
    stronghold_locale_close(&runtime_ru_locale);
    stronghold_mission_text_close(&runtime_ru_missions);
}

typedef struct {
    XsdkShader vertex;
    XsdkShader pixel;
    volatile uint32_t *vertices;
    bool ready;
} TgxRenderer;

static const XsdkVertexElement vertex_layout[] = {
    { .usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 0 },
    { .usage = XSDK_USAGE_TEXCOORD, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 8 }
};

static const char *const startup_baked_images[] = {
    /* Optional owner-supplied Stronghold DE campaign artwork; if absent,
     * retain the verified original Stronghold 1 fallback chain below. */
    "game:/GameData/bake/de-campaign-map-720p.shbe",
    "game:/GameData/bake/sh1-background-720p.shbe",
    "game:/GameData/bake/startup-screen-hd.shbe",
    "game:/GameData/bake/frontend-background-720p.shbe",
    "game:/GameData/bake/frontend-main.shbe",
    "game:/GameData/bake/startup-screen.shbe",
    "game:/GameData/bake/logo1.shbe"
};


static const char *asset_status(bool found, bool valid)
{
    if (!found)
        return "MISSING";
    return valid ? "VALID" : "INVALID";
}

static void append_overlay_text(
    char *buffer,
    size_t buffer_size,
    const char *text)
{
    if (buffer == NULL || buffer_size == 0u || text == NULL)
        return;

    size_t used = strlen(buffer);
    if (used >= buffer_size)
        return;

    while (*text != '\0' && used + 1u < buffer_size)
        buffer[used++] = *text++;
    buffer[used] = '\0';
}

static void build_overlay(
    char *buffer,
    size_t buffer_size,
    const StrongholdAssetProbe *assets,
    const StrongholdImage *image)
{
    if (buffer == NULL || buffer_size == 0u)
        return;

    (void)snprintf(
        buffer,
        buffer_size,
        "STRONGHOLD / XBOX 360\n"
        "NATIVE XEX2 - FREEBOOT / RGH / JTAG\n"
        "CORE DATA: %s  FOLDERS: %u/5\n"
        "MLB: %s (%u entries)\n"
        "TEX: %s (%u strings)\n"
        "IMAGE: %s (%ux%u)\n"
         "РУССКИЙ ТЕКСТ: ЖЯ\n"
#if defined(STRONGHOLD_K2_DEMO_ONLY)
        "K2 GM1 ATLAS — OFFLINE SHBE BAKE\n"
        "L STICK / D-PAD: PAN  LB+D-PAD: PAGE  LB+R STICK: ZOOM\n"
        "LT: SPEED  A: CENTER  BACK: EXIT",
#elif defined(STRONGHOLD_K3_MAP_ONLY)
        "K3 MAP PREVIEW — REAL MAP PREVIEW ONLY; GAMEPLAY LAYERS NOT INTERPRETED\n"
        "BACK: EXIT",
#elif defined(STRONGHOLD_DIAGNOSTIC_INPUT)
        "Y: GM1 ATLAS  X: MAP PREVIEW  B: STARTUP ART\n"
        "L STICK / D-PAD: PAN  LB+D-PAD: ATLAS PAGE\n"
        "LT: SLOW  RT: FAST  A: CENTER  BACK: EXIT",
#else
        "V8: LS CURSOR + EDGE SCROLL  RS CAMERA\n"
        "A LEFT CLICK  X RIGHT CLICK  Y STOP\n"
        "D-PAD GROUPS  LB/RB PREV/NEXT  LT/RT ZOOM\n"
        "R3 CENTER  B BACK  BACK MAP  START PAUSE\n"
        "RTS SIMULATION CALLBACKS: PENDING",
#endif
        assets->ready ? "READY" : "CHECK DATA",
        (unsigned)assets->core_dirs_found,
        asset_status(assets->mlb_found, assets->mlb_valid),
        (unsigned)assets->mlb_entries,
        asset_status(assets->tex_found, assets->tex_valid),
        (unsigned)assets->tex_strings,
        image->loaded ? "RENDERED" : "NOT FOUND",
        (unsigned)image->width,
        (unsigned)image->height);

    /* Append localized strings separately to avoid -Wformat-truncation while
     * preserving strict bounds for every target's overlay buffer. */
    append_overlay_text(buffer, buffer_size, runtime_ru_menu_line);
    append_overlay_text(buffer, buffer_size, "\n");
    append_overlay_text(buffer, buffer_size, runtime_ru_mission_line);
#if defined(STRONGHOLD_MISSION1_BOOT)
    append_overlay_text(buffer, buffer_size, "\n");
    append_overlay_text(buffer, buffer_size, runtime_ru_mission_hint_line);
    append_overlay_text(buffer, buffer_size, "\nМИССИЯ 1 BOOT: MAP WORLD + NATIVE LOOP");
#endif
}

static bool upload_rgba_image(
    const char *path,
    const char *format_name,
    uint32_t width,
    uint32_t height,
    uint8_t *rgba,
    size_t rgba_bytes,
    StrongholdImage *image)
{
    if (width == 0 || height == 0 ||
        width > XSDK_TEXTURE_MAX_SIZE || height > XSDK_TEXTURE_MAX_SIZE ||
        (size_t)width > SIZE_MAX / (size_t)height)
        return false;

    const size_t pixels = (size_t)width * (size_t)height;
    if (pixels > SIZE_MAX / 4u || rgba_bytes != pixels * 4u)
        return false;

    // Composite alpha over the same opaque colour used to clear the Xenos
    // target. This keeps transparent baked RGBA pixels visually consistent
    // without requiring a blend-state transition in the first renderer pass.
    const uint32_t background_red = (CLEAR_ARGB >> 16) & 0xFFu;
    const uint32_t background_green = (CLEAR_ARGB >> 8) & 0xFFu;
    const uint32_t background_blue = CLEAR_ARGB & 0xFFu;
    for (size_t i = 0; i < rgba_bytes; i += 4) {
        const uint32_t alpha = rgba[i + 3];
        const uint32_t inverse_alpha = 255u - alpha;
        rgba[i + 0] = (uint8_t)(((uint32_t)rgba[i + 0] * alpha +
                                 background_red * inverse_alpha + 127u) / 255u);
        rgba[i + 1] = (uint8_t)(((uint32_t)rgba[i + 1] * alpha +
                                 background_green * inverse_alpha + 127u) / 255u);
        rgba[i + 2] = (uint8_t)(((uint32_t)rgba[i + 2] * alpha +
                                 background_blue * inverse_alpha + 127u) / 255u);
        rgba[i + 3] = 0xFFu;
    }

    /*
     * Initialise first: XSDK computes the exact tiled texture layout without
     * allocating memory. Its GPU allocator rounds every allocation to 64 KiB
     * large pages, so reserve that physical footprint before calling it.
     */
    memset(&image->texture, 0, sizeof(image->texture));
    const NTSTATUS status = xsdk_texture_init(
        &image->texture, XSDK_FORMAT_R8G8B8A8, width, height, 1, true);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("%s: xsdk_texture_init(%ux%u) failed: 0x%08X",
                       format_name, (unsigned)width, (unsigned)height, (unsigned)status);
        return false;
    }

    uint32_t allocation_bytes = 0u;
    if (!stronghold_texture_allocation_bytes(
            image->texture.size_bytes, &allocation_bytes)) {
        xsdk_log_write("%s: invalid Xenos texture allocation size=%u",
                       format_name, (unsigned)image->texture.size_bytes);
        memset(&image->texture, 0, sizeof(image->texture));
        return false;
    }
    if (!stronghold_texture_budget_reserve(
            &runtime_texture_budget, allocation_bytes)) {
        xsdk_log_write(
            "%s: texture budget exceeded layout=%u allocation=%u used=%u limit=%u; rejecting image",
            format_name, (unsigned)image->texture.size_bytes,
            (unsigned)allocation_bytes,
            (unsigned)runtime_texture_budget.used_bytes,
            (unsigned)STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
        memset(&image->texture, 0, sizeof(image->texture));
        return false;
    }
    image->budget_bytes = allocation_bytes;

    volatile uint32_t *texture_memory = xsdk_gpu_alloc(image->texture.size_bytes);
    if (texture_memory == NULL) {
        const bool released = stronghold_texture_budget_release(
            &runtime_texture_budget, image->budget_bytes);
        xsdk_log_write(
            "%s: xsdk_gpu_alloc(%u) failed; budget_release=%u used=%u",
            format_name, (unsigned)image->texture.size_bytes,
            (unsigned)released, (unsigned)runtime_texture_budget.used_bytes);
        image->budget_bytes = 0u;
        memset(&image->texture, 0, sizeof(image->texture));
        return false;
    }
    xsdk_texture_attach(&image->texture, texture_memory);

    xsdk_texture_upload(&image->texture, 0, rgba, width * 4u);
    xsdk_gpu_invalidate(image->texture.address, image->texture.size_bytes);

    /*
     * Xenos performs bilinear filtering in hardware. Use it only for full-screen
     * photographic backgrounds; keep game tiles, GM1 atlases, fonts and UI on
     * point sampling so original pixel edges and palette colours stay exact.
     */
    const bool smooth_background =
        strstr(path, "sh1-background-720p.shbe") != NULL ||
        strstr(path, "startup-screen-hd.shbe") != NULL ||
        strstr(path, "frontend-background-720p.shbe") != NULL;
    const XsdkSampler sampler = {
        .mag_filter = smooth_background ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT,
        .min_filter = smooth_background ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT,
        .mip_filter = XSDK_FILTER_POINT,
        .address_u = XSDK_ADDRESS_CLAMP,
        .address_v = XSDK_ADDRESS_CLAMP
    };
    xsdk_texture_sampler_state(&image->sampler, &sampler);

    image->width = width;
    image->height = height;
    (void)snprintf(image->path, sizeof(image->path), "%s", path);
    image->loaded = true;

    xsdk_log_write(
        "%s: uploaded %s (%ux%u rgba=%u gpu=%u budget_used=%u/%u)",
        format_name, path, (unsigned)width, (unsigned)height,
        (unsigned)rgba_bytes, (unsigned)image->budget_bytes,
        (unsigned)runtime_texture_budget.used_bytes,
        (unsigned)STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
    return true;
}

#if defined(STRONGHOLD_XENIA_PROFILE)
static bool load_xenia_profile_fixture(StrongholdImage *image)
{
    enum { SIDE = 64u, PIXEL_BYTES = 4u };
    static uint8_t rgba[SIDE * SIDE * PIXEL_BYTES];
    for (uint32_t y = 0u; y < SIDE; ++y) {
        for (uint32_t x = 0u; x < SIDE; ++x) {
            const size_t offset = ((size_t)y * SIDE + x) * PIXEL_BYTES;
            const bool checker = (((x / 8u) ^ (y / 8u)) & 1u) != 0u;
            const bool diagonal = x == y || (x + y) == SIDE - 1u;
            rgba[offset + 0u] = diagonal ? 0xFFu : (checker ? 0x28u : 0xD8u);
            rgba[offset + 1u] = diagonal ? 0xFFu : (checker ? 0x50u : 0xB0u);
            rgba[offset + 2u] = diagonal ? 0xFFu : (checker ? 0xA0u : 0x38u);
            rgba[offset + 3u] = 0xFFu;
        }
    }
    return upload_rgba_image(
        "diagnostic:xenia-checkerboard",
        "Xenia diagnostic-only generated fixture",
        SIDE, SIDE, rgba, sizeof(rgba), image);
}
#endif


static uint8_t *read_asset_file(const char *path, size_t max_bytes, size_t *size_out)
{
    return stronghold_platform_read_file(path, max_bytes, size_out);
}

static bool load_shbe_image(
    const char *path,
    const char *format_name,
    StrongholdImage *image)
{
    size_t file_size = 0u;
    uint8_t *file_data = read_asset_file(
        path, MAX_BAKED_IMAGE_FILE_BYTES, &file_size);
    if (file_data == NULL)
        return false;

    StrongholdShbeImage baked = { 0 };
    if (!stronghold_shbe_decode_rgba8(file_data, file_size, &baked)) {
        xsdk_log_write("%s: rejected baked SHBE image %s", format_name, path);
        free(file_data);
        return false;
    }

    const bool uploaded = upload_rgba_image(
        path, format_name, baked.width, baked.height,
        baked.rgba, baked.rgba_bytes, image);
    free(file_data);
    return uploaded;
}

typedef struct {
    StrongholdImage *image;
    StrongholdMapWorld *world;
    uint8_t **world_storage;
} StrongholdMapPreviewLoadContext;

static bool load_first_map_preview(
    StrongholdImage *image,
    StrongholdMapWorld *world,
    uint8_t **world_storage);

static void load_startup_image(StrongholdImage *image)
{
    for (size_t i = 0u;
         i < sizeof(startup_baked_images) / sizeof(startup_baked_images[0]); ++i) {
        if (load_shbe_image(startup_baked_images[i], "SHBE startup", image))
            return;
    }
    xsdk_log_write("assets: no verified SHBE startup image found");
}

#ifndef STRONGHOLD_K3_MAP_ONLY
/*
 * Load the audited MAP-1002 GM1 banks one at a time and retain only compact
 * collection boundaries. Decoded atlas pixels and raw GM1 files are released
 * before the next resource is opened. Type 5 banks are validated as direct
 * images; type 3 banks are validated as multipart collections.
 */
static bool bind_runtime_map_gm1_commands(
    const StrongholdMapGm1DrawCommand *commands,
    size_t command_count)
{
    StrongholdMapGm1ResourceBank banks[STRONGHOLD_MAP_GM1_RESOURCE_COUNT] = { 0 };
    if (!stronghold_map_gm1_catalog_get_resource_banks(
            &runtime_gm1_catalog, banks)) {
        xsdk_log_write("GM1 bind: validated runtime catalog is unavailable");
        return false;
    }
    if (command_count > SIZE_MAX / sizeof(StrongholdMapGm1Binding))
        return false;

    StrongholdMapGm1Binding *bindings = NULL;
    if (command_count != 0u) {
        bindings = (StrongholdMapGm1Binding *)calloc(
            command_count, sizeof(*bindings));
        if (bindings == NULL) {
            xsdk_log_write("GM1 bind: binding list allocation failed");
            return false;
        }
    }

    bool bound = stronghold_map_bind_gm1_draw_commands(
        commands, command_count, banks, bindings, command_count);
    uint32_t collection_parts = 0u;
    uint32_t direct_images = 0u;
    uint32_t placed_count = 0u;
    StrongholdMapGm1PlacedPart *placed_parts = NULL;
    if (command_count > SIZE_MAX / sizeof(*placed_parts) ||
        command_count > STRONGHOLD_MAP_GM1_SCENE_STORE_MAX_PARTS) {
        bound = false;
    } else if (command_count != 0u) {
        placed_parts = (StrongholdMapGm1PlacedPart *)calloc(
            command_count, sizeof(*placed_parts));
        bound = bound && placed_parts != NULL;
    }

    for (size_t i = 0u; bound && i < command_count; ++i) {
        const StrongholdMapGm1DrawCommand *const command = &commands[i];
        const uint32_t resource_id = (uint32_t)command->resource;
        if (resource_id >= STRONGHOLD_MAP_GM1_RESOURCE_COUNT) {
            bound = false;
            break;
        }
        const StrongholdMapGm1CatalogResource *const resource =
            &runtime_gm1_catalog.resources[resource_id];
        if (resource->entries == NULL ||
            command->local_record >= resource->record_count) {
            bound = false;
            break;
        }

        const StrongholdGm1TileCollection *collection = NULL;
        if (bindings[i].kind == STRONGHOLD_GM1_BINDING_TILE_COLLECTION_PART) {
            if (bindings[i].collection_index >= resource->collection_count ||
                resource->collections == NULL) {
                bound = false;
                break;
            }
            collection = &resource->collections[bindings[i].collection_index];
            ++collection_parts;
        } else if (bindings[i].kind == STRONGHOLD_GM1_BINDING_IMAGE) {
            ++direct_images;
        } else {
            bound = false;
            break;
        }

        if (!stronghold_map_gm1_place_bound_part(
                command, &bindings[i], collection,
                &resource->entries[command->local_record], &placed_parts[i])) {
            bound = false;
            break;
        }
        ++placed_count;
    }

    const bool scene_ok = bound && placed_count == command_count &&
        stronghold_map_gm1_scene_store_replace(
            &runtime_map_gm1_scene, placed_parts, placed_count);
    const StrongholdMapGm1ScenePart *retained_scene = NULL;
    size_t retained_scene_count = 0u;
    uint64_t retained_scene_revision = 0u;
    const bool scene_retained = scene_ok &&
        stronghold_map_gm1_scene_store_view(
            &runtime_map_gm1_scene, &retained_scene,
            &retained_scene_count, &retained_scene_revision);
    xsdk_log_write(
        "GM1 bind: commands=%u collection-parts=%u direct-images=%u status=%s",
        (unsigned)command_count, (unsigned)collection_parts,
        (unsigned)direct_images, bound ? "PASS" : "FAIL");
    xsdk_log_write(
        "GM1 scene store: retained=%u/%u revision=%llu status=%s (lattice records; no pixel projection inferred)",
        (unsigned)retained_scene_count, (unsigned)command_count,
        (unsigned long long)retained_scene_revision,
        scene_retained ? "READY" : "FAILED");
    (void)retained_scene;
    free(placed_parts);
    free(bindings);
    return scene_ok;
}

static void inspect_map_tile_layer(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint32_t section_id,
    uint8_t element_width)
{
    const StrongholdMapSectionInfo *entry = NULL;
    for (uint32_t i = 0; i < directory->section_count; ++i) {
        if (directory->sections[i].id == section_id) {
            entry = &directory->sections[i];
            break;
        }
    }
    if (entry == NULL) {
        xsdk_log_write("map: tile layer %u absent", (unsigned)section_id);
        return;
    }
    if (entry->uncompressed_size > MAX_MAP_SECTION_BYTES) {
        xsdk_log_write(
            "map: tile layer %u exceeds %u-byte decode cap",
            (unsigned)section_id, (unsigned)MAX_MAP_SECTION_BYTES);
        return;
    }

    uint8_t *decoded = (uint8_t *)malloc((size_t)entry->uncompressed_size);
    if (decoded == NULL) {
        xsdk_log_write("map: tile layer %u allocation failed", (unsigned)section_id);
        return;
    }

    size_t decoded_size = 0u;
    bool crc_matches = false;
    const bool decoded_ok = stronghold_map_directory_decode_section(
        file_data, file_size, directory_offset, directory, section_id,
        decoded, (size_t)entry->uncompressed_size, &decoded_size, &crc_matches);

    StrongholdMapTileLayer layer = { 0 };
    if (decoded_ok &&
        stronghold_map_tile_layer_init(decoded, decoded_size, element_width, &layer)) {
        uint32_t sample_value = 0u;
        StrongholdMapTilePosition sample_position;
        const bool sample_ok =
            stronghold_map_tile_layer_get(&layer, 39999u, &sample_value) &&
            stronghold_map_tile_position(39999u, &sample_position);
        xsdk_log_write(
            "map: layer %u valid (%u entries, %u-byte values), centre sample %s value=%u tile=%u,%u",
            (unsigned)section_id,
            (unsigned)layer.element_count,
            (unsigned)layer.element_width,
            sample_ok ? "OK" : "FAIL",
            (unsigned)sample_value,
            sample_ok ? (unsigned)sample_position.tile_x : 0u,
            sample_ok ? (unsigned)sample_position.tile_y : 0u);
        if (entry->compression != 0u && !crc_matches)
            xsdk_log_write("map: layer %u CRC status invalid", (unsigned)section_id);

        /*
         * Section 1002 is the audited global GM1 record-reference stream.
         * Resolve IDs for telemetry only: this does not infer terrain classes,
         * draw order, elevation, or a complete MAP-to-world rendering model.
         */
        if (section_id == 1002u && layer.element_width == 2u) {
            /*
             * Build the same typed, serialized-order command stream that the
             * future GM1/Xenos renderer will consume. This is still telemetry:
             * no terrain pixels are submitted and no unknown IDs are clamped.
             */
            const size_t command_capacity = (size_t)layer.element_count;
            StrongholdMapGm1DrawCommand *commands =
                (StrongholdMapGm1DrawCommand *)calloc(
                    command_capacity, sizeof(*commands));
            StrongholdMapGm1DrawListStats draw_stats = { 0 };
            if (commands == NULL) {
                xsdk_log_write(
                    "map: GM1 draw-list allocation failed (%u commands)",
                    (unsigned)layer.element_count);
            } else if (!stronghold_map_build_gm1_draw_list(
                           &layer, commands, command_capacity, &draw_stats)) {
                xsdk_log_write("map: GM1 draw-list build rejected section 1002");
            } else {
                xsdk_log_write(
                    "map: GM1 draw-list ready commands=%u unresolved=%u capacity=%u",
                    (unsigned)draw_stats.command_count,
                    (unsigned)draw_stats.unresolved_count,
                    (unsigned)command_capacity);
                if (draw_stats.unresolved_count == 0u) {
                    (void)bind_runtime_map_gm1_commands(
                        commands, draw_stats.command_count);
                } else {
                    xsdk_log_write(
                        "GM1 bind: skipped because MAP 1002 has %u unresolved IDs",
                        (unsigned)draw_stats.unresolved_count);
                }
                for (uint32_t resource = 0u;
                     resource < (uint32_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT;
                     ++resource) {
                    xsdk_log_write(
                        "map: GM1 refs %s=%u",
                        stronghold_map_gm1_resource_name(
                            (StrongholdMapGm1Resource)resource),
                        (unsigned)draw_stats.resource_counts[resource]);
                }
                if (stronghold_map_gm1_catalog_is_complete(&runtime_gm1_catalog)) {
                    StrongholdMapGm1CatalogStats metadata_stats = { 0 };
                    if (stronghold_map_gm1_catalog_analyze_draw_list(
                            &runtime_gm1_catalog, commands,
                            draw_stats.command_count, &metadata_stats)) {
                        xsdk_log_write(
                            "map: GM1 metadata references=%u type3=%u type5=%u multipart-parts=%u",
                            (unsigned)metadata_stats.resolved_references,
                            (unsigned)metadata_stats.type3_references,
                            (unsigned)metadata_stats.type5_references,
                            (unsigned)metadata_stats.multipart_part_references);
                        for (uint32_t resource = 0u;
                             resource < (uint32_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT;
                             ++resource) {
                            xsdk_log_write(
                                "map: GM1 metadata %s unique-records=%u collections=%u",
                                stronghold_map_gm1_resource_name(
                                    (StrongholdMapGm1Resource)resource),
                                (unsigned)metadata_stats.unique_local_records[resource],
                                (unsigned)metadata_stats.referenced_collections[resource]);
                        }
                    } else {
                        xsdk_log_write("map: GM1 metadata catalog rejected draw-list");
                    }
                } else {
                    xsdk_log_write("map: GM1 metadata catalog unavailable; reference check skipped");
                }
                if (draw_stats.command_count != 0u) {
                    const StrongholdMapGm1DrawCommand *first = &commands[0];
                    const StrongholdMapGm1DrawCommand *last =
                        &commands[draw_stats.command_count - 1u];
                    xsdk_log_write(
                        "map: GM1 painter order first=%u last=%u first_tile=%u,%u last_tile=%u,%u",
                        (unsigned)first->serialized_index,
                        (unsigned)last->serialized_index,
                        (unsigned)first->tile_x,
                        (unsigned)first->tile_y,
                        (unsigned)last->tile_x,
                        (unsigned)last->tile_y);
                }
            }
            free(commands);
        }
    } else {
        xsdk_log_write(
            "map: layer %u decoded=%s but tile stream size/layout is not 80,400 x %u bytes",
            (unsigned)section_id,
            decoded_ok ? "yes" : "no",
            (unsigned)element_width);
    }
    free(decoded);
}

#endif /* !STRONGHOLD_K3_MAP_ONLY */

static bool load_map_preview(
    const char *path,
    StrongholdImage *image,
    StrongholdMapWorld *world,
    uint8_t **world_storage)
{
    size_t file_size = 0u;
    uint8_t *file_data = read_asset_file(path, MAX_MAP_FILE_BYTES, &file_size);
    if (file_data == NULL)
        return false;

    uint8_t *candidate_world_storage = NULL;
    StrongholdMapWorld candidate_world = { 0 };
    if (world != NULL && world_storage != NULL && *world_storage == NULL) {
        const size_t required = stronghold_map_world_required_storage();
        candidate_world_storage = (uint8_t *)malloc(required);
        if (candidate_world_storage != NULL) {
            const StrongholdMapWorldStatus world_status =
                stronghold_map_world_load(
                    file_data, file_size, candidate_world_storage,
                    required, &candidate_world);
            if (world_status != STRONGHOLD_MAP_WORLD_OK) {
                xsdk_log_write(
                    "MAP_WORLD_RUNTIME=UNAVAILABLE status=%u (preview fallback retained)",
                    (unsigned)world_status);
                free(candidate_world_storage);
                candidate_world_storage = NULL;
                candidate_world = (StrongholdMapWorld){ 0 };
            }
        } else {
            xsdk_log_write(
                "MAP_WORLD_RUNTIME=UNAVAILABLE allocation=%u (preview fallback retained)",
                (unsigned)required);
        }
    }

#ifndef STRONGHOLD_K3_MAP_ONLY
    /*
     * Keep preview rendering as a fallback, but also walk the real container
     * and validate candidate section payloads without assigning gameplay semantics.
     */
    StrongholdMapContainer container = { 0 };
    if (stronghold_map_container_parse(file_data, file_size, &container)) {
        static const struct {
            uint32_t section_id;
            uint8_t element_width;
        } tile_layers[] = {
            { 1001u, 2u }, /* Sourcehold uint16 tile stream; semantics unverified */
            { 1002u, 2u }, /* GM1 global record-reference stream */
            { 1004u, 2u }, /* Sourcehold uint16 tile stream; semantics unverified */
            { 1006u, 1u }, /* Sourcehold uint8 tile stream; semantics unverified */
            { 1008u, 2u }, /* Sourcehold raw uint16 tile stream */
            { 1036u, 2u }, /* Sourcehold uint16 tile stream; semantics unverified */
            { 1037u, 1u }  /* Sourcehold uint8 tile stream; semantics unverified */
        };

        xsdk_log_write(
            "map: container valid (%u sections, %u directory slots, offset %u)",
            (unsigned)container.directory.section_count,
            (unsigned)container.directory.slot_count,
            (unsigned)container.directory_offset);
        for (size_t i = 0; i < sizeof(tile_layers) / sizeof(tile_layers[0]); ++i) {
            inspect_map_tile_layer(
                file_data,
                file_size,
                container.directory_offset,
                &container.directory,
                tile_layers[i].section_id,
                tile_layers[i].element_width);
        }
    } else {
        xsdk_log_write("map: gameplay directory not validated; preview-only fallback");
    }

#endif /* !STRONGHOLD_K3_MAP_ONLY */

    StrongholdMapPreview preview = { 0 };
    const bool decoded_ok = stronghold_map_decode_preview(file_data, file_size, &preview);
    if (!decoded_ok) {
        free(candidate_world_storage);
        free(file_data);
        xsdk_log_write("map: unable to decode preview in %s", path);
        return false;
    }

    xsdk_log_write(
        "map: preview %s is %ux%u; CRC %s (expected %08X, got %08X)",
        path,
        (unsigned)preview.width,
        (unsigned)preview.height,
        preview.crc_matches ? "valid" : "mismatch",
        (unsigned)preview.expected_crc32,
        (unsigned)preview.actual_crc32);

    /* A decoded preview with a bad CRC is not a trusted render input.
     * Reject it before texture allocation/upload; do not silently display
     * corrupted pixels or accept an unexpected preview geometry. */
    if (!preview.crc_matches ||
        preview.width != STRONGHOLD_MAP_PREVIEW_SIDE ||
        preview.height != STRONGHOLD_MAP_PREVIEW_SIDE) {
        xsdk_log_write(
            "map: preview rejected (crc=%u dimensions=%ux%u expected=%u)",
            (unsigned)preview.crc_matches,
            (unsigned)preview.width,
            (unsigned)preview.height,
            (unsigned)STRONGHOLD_MAP_PREVIEW_SIDE);
        stronghold_map_preview_free(&preview);
        free(candidate_world_storage);
        free(file_data);
        return false;
    }

    const bool uploaded = upload_rgba_image(
        path, "map", preview.width, preview.height, preview.rgba, preview.rgba_bytes, image);
    stronghold_map_preview_free(&preview);
    free(file_data);

    if (uploaded && candidate_world_storage != NULL &&
        world != NULL && world_storage != NULL) {
        StrongholdMapWorldTile sample = { 0 };
        if (stronghold_map_world_get_tile_by_index(
                &candidate_world, 39999u, &sample)) {
            *world = candidate_world;
            *world_storage = candidate_world_storage;
            xsdk_log_write(
                "MAP_WORLD_RUNTIME=READY version=%u sections=%u bytes=%u sample=OK s1001=%u s1002=%u s1003=%u s1004=%u s1005=%u s1006=%u s1008=%u s1036=%u s1037=%u s1045=%u",
                (unsigned)world->map_version_tag,
                (unsigned)world->section_count,
                (unsigned)world->storage_bytes,
                (unsigned)sample.section_1001,
                (unsigned)sample.section_1002,
                (unsigned)sample.section_1003,
                (unsigned)sample.section_1004,
                (unsigned)sample.section_1005,
                (unsigned)sample.section_1006,
                (unsigned)sample.section_1008,
                (unsigned)sample.section_1036,
                (unsigned)sample.section_1037,
                (unsigned)sample.section_1045);
            candidate_world_storage = NULL;
        } else {
            xsdk_log_write(
                "MAP_WORLD_RUNTIME=UNAVAILABLE sample-read-failed (preview retained)");
        }
    }
    free(candidate_world_storage);
    return uploaded;
}

#if !defined(STRONGHOLD_MISSION1_BOOT)
static bool try_map_preview_path(const char *path, void *context)
{
    StrongholdMapPreviewLoadContext *load =
        (StrongholdMapPreviewLoadContext *)context;
    if (load == NULL || load->image == NULL)
        return false;
    return load_map_preview(
        path, load->image, load->world, load->world_storage);
}
#endif


static bool load_first_map_preview(
    StrongholdImage *image,
    StrongholdMapWorld *world,
    uint8_t **world_storage)
{
    if (image == NULL)
        return false;
#if defined(STRONGHOLD_MISSION1_BOOT)
    StrongholdMapPreviewLoadContext load = {
        .image = image,
        .world = world,
        .world_storage = world_storage
    };
    if (load_map_preview(
            "game:/GameData/maps/mission1.map",
            load.image, load.world, load.world_storage)) {
        xsdk_log_write(
            "MISSION1_MAP_BOOT=READY path=game:/GameData/maps/mission1.map");
        return true;
    }
    xsdk_log_write(
        "MISSION1_MAP_BOOT=FAIL path=game:/GameData/maps/mission1.map");
    return false;
#else
    StrongholdMapPreviewLoadContext load = {
        .image = image,
        .world = world,
        .world_storage = world_storage
    };
    return stronghold_platform_visit_maps(try_map_preview_path, &load);
#endif
}

static uint64_t runtime_time_us(void)
{
    static bool failure_logged;
    uint64_t now_us = 0u;
    if (!stronghold_monotonic_time_us(&now_us)) {
        if (!failure_logged)
            xsdk_log_write("runtime clock: CLOCK_MONOTONIC query failed; timing samples invalid");
        failure_logged = true;
        return 0u;
    }
    return now_us;
}

#if defined(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS) && !defined(STRONGHOLD_XENIA_PROFILE)
enum {
    STRONGHOLD_GPU_PROFILE_FRAMES = 16u,
    STRONGHOLD_GPU_PROFILE_SLOT_WORDS = 4u,
    STRONGHOLD_GPU_PROFILE_PENDING = 2u,
    STRONGHOLD_GPU_PROFILE_UNWRITTEN = UINT32_MAX
};

typedef struct {
    volatile uint32_t *clock_words;
    uint32_t submitted;
    uint32_t read;
    uint64_t window_gpu_us;
    uint32_t window_gpu_max_us;
    uint32_t window_samples;
    uint32_t dropped_frames;
    bool frame_active;
} StrongholdGpuFrameProfiler;

static volatile uint32_t *runtime_gpu_frame_clock_slot(
    StrongholdGpuFrameProfiler *profiler,
    uint32_t sequence,
    uint32_t end)
{
    const uint32_t slot = ((sequence % STRONGHOLD_GPU_PROFILE_FRAMES) * 2u + end) *
        STRONGHOLD_GPU_PROFILE_SLOT_WORDS;
    return &profiler->clock_words[slot];
}

static bool runtime_gpu_frame_clock_written(volatile const uint32_t *slot)
{
    return stronghold_frame_clock_sample_complete(
        slot, STRONGHOLD_GPU_PROFILE_UNWRITTEN);
}

static void runtime_gpu_frame_profile_open(StrongholdGpuFrameProfiler *profiler)
{
    if (profiler == NULL)
        return;
    memset(profiler, 0, sizeof(*profiler));
    profiler->clock_words = xsdk_gpu_alloc(
        STRONGHOLD_GPU_PROFILE_FRAMES * 2u *
        STRONGHOLD_GPU_PROFILE_SLOT_WORDS * sizeof(uint32_t));
    if (profiler->clock_words == NULL) {
        xsdk_log_write("PERF_GPU_TIMESTAMP=DISABLED reason=xsdk_gpu_alloc_failed");
        return;
    }
    const uint32_t words = STRONGHOLD_GPU_PROFILE_FRAMES * 2u *
        STRONGHOLD_GPU_PROFILE_SLOT_WORDS;
    for (uint32_t i = 0u; i < words; ++i)
        profiler->clock_words[i] = STRONGHOLD_GPU_PROFILE_UNWRITTEN;
    __asm__ volatile("sync" ::: "memory");
    xsdk_log_write(
        "PERF_GPU_TIMESTAMP=READY slots=%u pending=%u clock_hz=498750000",
        STRONGHOLD_GPU_PROFILE_FRAMES,
        STRONGHOLD_GPU_PROFILE_PENDING);
}

static void runtime_gpu_frame_profile_begin(StrongholdGpuFrameProfiler *profiler)
{
    if (profiler == NULL || profiler->clock_words == NULL || profiler->frame_active)
        return;
    if (profiler->submitted - profiler->read >=
        STRONGHOLD_GPU_PROFILE_FRAMES - STRONGHOLD_GPU_PROFILE_PENDING) {
        if (profiler->dropped_frames != UINT32_MAX)
            ++profiler->dropped_frames;
        return;
    }

    volatile uint32_t *const begin =
        runtime_gpu_frame_clock_slot(profiler, profiler->submitted, 0u);
    volatile uint32_t *const end =
        runtime_gpu_frame_clock_slot(profiler, profiler->submitted, 1u);
    for (uint32_t i = 0u; i < STRONGHOLD_GPU_PROFILE_SLOT_WORDS; ++i) {
        begin[i] = STRONGHOLD_GPU_PROFILE_UNWRITTEN;
        end[i] = STRONGHOLD_GPU_PROFILE_UNWRITTEN;
    }
    __asm__ volatile("sync" ::: "memory");
    /* This diagnostic timestamp boundary waits for preceding work and perturbs
     * overlap; it is deliberately compiled out of normal XEX builds. */
    xsdk_gpu_write_clock(xsdk_gpu_address(begin), true);
    profiler->frame_active = true;
}

static void runtime_gpu_frame_profile_end(StrongholdGpuFrameProfiler *profiler)
{
    if (profiler == NULL || profiler->clock_words == NULL || !profiler->frame_active)
        return;
    volatile uint32_t *const end =
        runtime_gpu_frame_clock_slot(profiler, profiler->submitted, 1u);
    xsdk_gpu_write_clock(xsdk_gpu_address(end), true);
    ++profiler->submitted;
    profiler->frame_active = false;
}

static void runtime_gpu_frame_profile_collect(StrongholdGpuFrameProfiler *profiler)
{
    if (profiler == NULL || profiler->clock_words == NULL)
        return;
    while (profiler->read + STRONGHOLD_GPU_PROFILE_PENDING < profiler->submitted) {
        volatile const uint32_t *const begin =
            runtime_gpu_frame_clock_slot(profiler, profiler->read, 0u);
        volatile const uint32_t *const end =
            runtime_gpu_frame_clock_slot(profiler, profiler->read, 1u);
        if (!runtime_gpu_frame_clock_written(begin) ||
            !runtime_gpu_frame_clock_written(end))
            break;
        __asm__ volatile("sync" ::: "memory");
        const uint64_t begin_ticks = xsdk_gpu_clock_value(begin);
        const uint64_t end_ticks = xsdk_gpu_clock_value(end);
        if (end_ticks >= begin_ticks) {
            const uint64_t elapsed_us =
                stronghold_frame_ticks_to_us(end_ticks - begin_ticks);
            if (UINT64_MAX - profiler->window_gpu_us < elapsed_us)
                profiler->window_gpu_us = UINT64_MAX;
            else
                profiler->window_gpu_us += elapsed_us;
            const uint32_t sample_us = elapsed_us > UINT32_MAX
                ? UINT32_MAX : (uint32_t)elapsed_us;
            if (sample_us > profiler->window_gpu_max_us)
                profiler->window_gpu_max_us = sample_us;
            if (profiler->window_samples != UINT32_MAX)
                ++profiler->window_samples;
        }
        ++profiler->read;
    }
}

static void runtime_gpu_frame_profile_window(
    StrongholdGpuFrameProfiler *profiler,
    uint32_t *samples,
    uint32_t *average_us,
    uint32_t *max_us,
    uint32_t *dropped_frames)
{
    if (samples != NULL)
        *samples = profiler != NULL ? profiler->window_samples : 0u;
    if (average_us != NULL) {
        const uint64_t average = profiler != NULL && profiler->window_samples != 0u
            ? profiler->window_gpu_us / profiler->window_samples : 0u;
        *average_us = average > UINT32_MAX ? UINT32_MAX : (uint32_t)average;
    }
    if (max_us != NULL)
        *max_us = profiler != NULL ? profiler->window_gpu_max_us : 0u;
    if (dropped_frames != NULL)
        *dropped_frames = profiler != NULL ? profiler->dropped_frames : 0u;
    if (profiler != NULL) {
        profiler->window_gpu_us = 0u;
        profiler->window_gpu_max_us = 0u;
        profiler->window_samples = 0u;
        profiler->dropped_frames = 0u;
    }
}

static void runtime_gpu_frame_profile_close(
    StrongholdGpuFrameProfiler *profiler,
    bool gpu_idle)
{
    if (profiler == NULL || profiler->clock_words == NULL)
        return;
    if (gpu_idle)
        xsdk_gpu_free(profiler->clock_words);
    /* If the final fence failed, leave GPU-visible storage allocated until
     * title termination rather than free memory the command processor may use. */
    profiler->clock_words = NULL;
}
#endif

#if defined(STRONGHOLD_XENIA_PROFILE)
/* Xenia's offscreen target has no vblank. Pace its diagnostic loop to the
 * console's 60 Hz target so the guest does not enqueue GPU work unboundedly. */
static void xenia_profile_pace_frame(uint64_t frame_start_us)
{
    const uint64_t now_us = runtime_time_us();
    if (now_us < frame_start_us)
        return;

    const uint64_t elapsed_us = now_us - frame_start_us;
    const uint64_t frame_period_us = 16667u;
    if (elapsed_us >= frame_period_us)
        return;

    const int64_t relative_interval_100ns =
        -(int64_t)((frame_period_us - elapsed_us) * 10u);
    const NTSTATUS status = KeDelayExecutionThread(
        0u, 0u, &relative_interval_100ns);
    if (!NT_SUCCESS(status))
        xsdk_log_write(
            "XENIA_PROFILE_PACING_FAIL status=0x%08X",
            (unsigned)status);
}
#endif

static uint32_t camera_view_extent(
    uint32_t screen_extent, uint32_t image_extent, int32_t zoom_q16)
{
    if (screen_extent == 0u || image_extent == 0u || zoom_q16 <= 0)
        return 1u;
    const uint64_t extent =
        ((uint64_t)screen_extent << 16) / (uint32_t)zoom_q16;
    if (extent == 0u)
        return 1u;
    return extent > image_extent ? image_extent : (uint32_t)extent;
}

#if !defined(STRONGHOLD_K2_DEMO_ONLY)
static bool load_first_map_preview_profiled(
    StrongholdImage *image,
    StrongholdMapWorld *world,
    uint8_t **world_storage)
{
    const uint64_t start_us = runtime_time_us();
    const bool loaded = load_first_map_preview(image, world, world_storage);
    const uint64_t elapsed_us = runtime_time_us() - start_us;
    xsdk_log_write("PERF_MAP_LOAD elapsed_us=%llu loaded=%u",
                   (unsigned long long)elapsed_us, (unsigned)loaded);
    return loaded;
}
#endif


static bool load_baked_tile_atlas_page(
    uint32_t page_index,
    StrongholdImage *image)
{
    char path[STRONGHOLD_BAKED_ATLAS_PATH_BYTES];
    if (!stronghold_baked_atlas_path(page_index, path, sizeof(path)))
        return false;
    return load_shbe_image(path, "GM1 baked atlas", image);
}

static bool load_baked_tile_atlas(StrongholdImage *image)
{
    return load_baked_tile_atlas_page(0u, image);
}

#if defined(STRONGHOLD_K2_DEMO_ONLY)
typedef struct {
    StrongholdImage *image;
    bool loaded;
} RuntimeGm1LoadContext;

static bool try_runtime_gm1_tileset(const char *path, void *opaque)
{
    RuntimeGm1LoadContext *context = (RuntimeGm1LoadContext *)opaque;
    if (context == NULL || context->image == NULL || path == NULL)
        return false;

    /*
     * Directory enumeration order is not a resource identity. The diagnostic
     * terrain atlas must use the known land tileset, never whichever TYPE_TILE
     * file the filesystem happens to return first.
     */
    const size_t path_length = strlen(path);
    static const char expected_suffix[] = "/tile_land8.gm1";
    const size_t suffix_length = sizeof(expected_suffix) - 1u;
    if (path_length < suffix_length ||
        strcmp(path + path_length - suffix_length, expected_suffix) != 0)
        return false;

    size_t file_size = 0u;
    uint8_t *file_data = stronghold_platform_read_file(
        path, MAX_MAP_FILE_BYTES, &file_size);
    if (file_data == NULL)
        return false;

    StrongholdGm1Tileset tileset = { 0 };
    const bool decoded = stronghold_gm1_decode_tiles(
        file_data, file_size, &tileset);
    free(file_data);
    if (!decoded || tileset.tile_count == 0u || tileset.tile_count > 2048u) {
        stronghold_gm1_tileset_free(&tileset);
        return false;
    }

    enum { ATLAS_COLUMNS = 32u };
    const uint32_t rows =
        (tileset.tile_count + ATLAS_COLUMNS - 1u) / ATLAS_COLUMNS;
    const uint32_t width = ATLAS_COLUMNS * STRONGHOLD_GM1_TILE_WIDTH;
    const uint32_t height = rows * STRONGHOLD_GM1_TILE_HEIGHT;
    const size_t atlas_bytes = (size_t)width * height * 4u;
    uint8_t *atlas = (uint8_t *)calloc(1u, atlas_bytes);
    if (atlas == NULL) {
        stronghold_gm1_tileset_free(&tileset);
        return false;
    }

    const size_t tile_bytes = STRONGHOLD_GM1_TILE_RGBA_BYTES;
    for (uint32_t tile = 0u; tile < tileset.tile_count; ++tile) {
        const uint32_t column = tile % ATLAS_COLUMNS;
        const uint32_t row = tile / ATLAS_COLUMNS;
        for (uint32_t y = 0u; y < STRONGHOLD_GM1_TILE_HEIGHT; ++y) {
            const size_t source_offset =
                (size_t)tile * tile_bytes +
                (size_t)y * STRONGHOLD_GM1_TILE_WIDTH * 4u;
            const size_t destination_offset =
                ((size_t)row * STRONGHOLD_GM1_TILE_HEIGHT + y) *
                    width * 4u +
                (size_t)column * STRONGHOLD_GM1_TILE_WIDTH * 4u;
            memcpy(atlas + destination_offset,
                   tileset.rgba + source_offset,
                   STRONGHOLD_GM1_TILE_WIDTH * 4u);
        }
    }

    const uint32_t decoded_tile_count = tileset.tile_count;
    const bool uploaded = upload_rgba_image(
        path, "Runtime GM1 terrain tileset", width, height,
        atlas, atlas_bytes, context->image);
    free(atlas);
    stronghold_gm1_tileset_free(&tileset);
    context->loaded = uploaded;
    if (uploaded) {
        xsdk_log_write(
            "GM1 runtime: decoded %u original terrain tiles from %s into %ux%u atlas",
            (unsigned)decoded_tile_count, path,
            (unsigned)width, (unsigned)height);
    }
    return uploaded;
}

static bool load_runtime_gm1_tileset(StrongholdImage *image)
{
    RuntimeGm1LoadContext context = { image, false };
    if (stronghold_platform_visit_gm1(
            try_runtime_gm1_tileset, &context) && context.loaded)
        return true;
    return load_baked_tile_atlas(image);
}
#endif

#if !defined(STRONGHOLD_K2_DEMO_ONLY) && \
    !defined(STRONGHOLD_K3_MAP_ONLY) && \
    !defined(STRONGHOLD_XENIA_PROFILE)
/*
 * Load the six exact GM1 resources referenced by the audited MAP-1002
 * crosswalk. Each file is decoded and released before the next one is opened,
 * keeping peak memory bounded. This is a startup integrity pass, not terrain
 * rendering: the crosswalk does not yet establish all map-layer semantics.
 */
static bool audit_runtime_gm1_registry(void)
{
    enum { MAX_GM1_RESOURCE_BYTES = 16 * 1024 * 1024 };
    uint32_t passed = 0u;

    for (uint32_t i = 0u;
         i < (uint32_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT; ++i) {
        StrongholdMapGm1ResourceInfo resource = { 0 };
        if (!stronghold_map_gm1_get_resource_info(
                (StrongholdMapGm1Resource)i, &resource)) {
            xsdk_log_write("GM1 registry: missing descriptor for resource %u",
                           (unsigned)i);
            continue;
        }

        char path[STRONGHOLD_PLATFORM_PATH_BYTES];
        const int written = snprintf(
            path, sizeof(path), "game:/GameData/gm/%s", resource.filename);
        if (written <= 0 || (size_t)written >= sizeof(path)) {
            xsdk_log_write("GM1 registry: invalid path for %s", resource.filename);
            continue;
        }

        size_t file_size = 0u;
        uint8_t *file_data = stronghold_platform_read_file(
            path, MAX_GM1_RESOURCE_BYTES, &file_size);
        if (file_data == NULL) {
            xsdk_log_write("GM1 registry: missing/unreadable %s", path);
            continue;
        }

        StrongholdGm1EntryInfo first = { 0 };
        const bool header_ok = stronghold_gm1_get_entry_info(
            file_data, file_size, 0u, &first);
        const bool identity_ok = header_ok &&
            first.entry_count == resource.record_count &&
            first.data_type == resource.gm1_type;

        uint32_t decoded_records = 0u;
        bool payload_ok = false;
        uint32_t collection_count = 0u;
        const bool catalog_ok = identity_ok &&
            stronghold_map_gm1_catalog_add_resource(
                &runtime_gm1_catalog, (StrongholdMapGm1Resource)i,
                file_data, file_size);

        if (identity_ok && resource.gm1_type == 3u) {
            /* Type 3: RGB555 diamond records plus multipart TGX collections. */
            StrongholdGm1Tileset tileset = { 0 };
            StrongholdGm1TileCollections collections = { 0 };
            const bool tiles_ok = stronghold_gm1_decode_tiles(
                file_data, file_size, &tileset);
            const bool collections_ok = stronghold_gm1_decode_tile_collections(
                file_data, file_size, &collections);
            decoded_records = tileset.tile_count;
            collection_count = collections.collection_count;
            payload_ok = tiles_ok && collections_ok &&
                decoded_records == resource.record_count;
            stronghold_gm1_tile_collections_free(&collections);
            stronghold_gm1_tileset_free(&tileset);
        } else if (identity_ok && resource.gm1_type == 5u) {
            /*
             * Type 5 is ARGB1555 with seven omitted transparent rows.
             * It is not a type-3 diamond/TGX collection stream.
             * Decode every record using the dedicated image decoder.
             */
            payload_ok = true;
            for (uint32_t entry = 0u; entry < first.entry_count; ++entry) {
                StrongholdGm1Image image = { 0 };
                if (!stronghold_gm1_decode_image(
                        file_data, file_size, entry, &image)) {
                    payload_ok = false;
                    break;
                }
                ++decoded_records;
                stronghold_gm1_image_free(&image);
            }
            payload_ok = payload_ok &&
                decoded_records == resource.record_count;
        }

        const bool resource_ok = identity_ok && payload_ok && catalog_ok;
        xsdk_log_write(
            "GM1 registry: %s bytes=%u type=%u records=%u/%u collections=%u payload=%s catalog=%s status=%s",
            resource.filename,
            (unsigned)file_size,
            (unsigned)(header_ok ? first.data_type : 0u),
            (unsigned)decoded_records,
            (unsigned)resource.record_count,
            (unsigned)collection_count,
            payload_ok ? "OK" : "FAIL",
            catalog_ok ? "OK" : "FAIL",
            resource_ok ? "PASS" : "FAIL");

        if (resource_ok)
            ++passed;
        free(file_data);
    }

    const bool catalog_complete =
        stronghold_map_gm1_catalog_is_complete(&runtime_gm1_catalog);
    xsdk_log_write(
        "GM1 registry audit: %u/%u exact resources passed; metadata catalog=%s",
        (unsigned)passed,
        (unsigned)STRONGHOLD_MAP_GM1_RESOURCE_COUNT,
        catalog_complete ? "READY" : "INCOMPLETE");
    return passed == (uint32_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT &&
        catalog_complete;
}
#endif

static bool baked_atlas_path_exists(const char *path, void *context)
{
    (void)context;
    return stronghold_platform_path_exists(path, false);
}

static void append_baked_atlas_page_label(
    char *overlay,
    size_t overlay_capacity,
    uint32_t page_index,
    uint32_t page_count)
{
    if (overlay == NULL || overlay_capacity == 0u || page_count <= 1u)
        return;

    const size_t used = strlen(overlay);
    if (used >= overlay_capacity)
        return;
    (void)snprintf(
        overlay + used,
        overlay_capacity - used,
        "\nATLAS PAGE %u/%u  LB + D-PAD: CHANGE PAGE",
        (unsigned)(page_index + 1u),
        (unsigned)page_count);
}

static bool init_tgx_renderer(TgxRenderer *renderer)
{
    NTSTATUS status = xsdk_shader_load(
        &renderer->vertex, tgx_vert.container, tgx_vert.container_bytes);
    if (NT_SUCCESS(status))
        status = xsdk_shader_load(
            &renderer->pixel, tgx_frag.container, tgx_frag.container_bytes);
    if (NT_SUCCESS(status))
        status = xsdk_shader_set_vertex_layout(
            &renderer->vertex,
            vertex_layout,
            (uint32_t)(sizeof(vertex_layout) / sizeof(vertex_layout[0])),
            (const uint32_t[]){ QUAD_FLOATS * 4u });

    if (!NT_SUCCESS(status)) {
        xsdk_log_write("tgx: shader setup failed: 0x%08X", (unsigned)status);
        return false;
    }

    renderer->vertices = xsdk_gpu_alloc(QUAD_VERTEX_BYTES);
    if (renderer->vertices == NULL) {
        xsdk_log_write("tgx: vertex buffer allocation failed");
        return false;
    }

    renderer->ready = true;
    return true;
}

static void write_quad_vertices(
    volatile uint32_t *gpu_vertices,
    uint32_t image_width,
    uint32_t image_height,
    uint32_t screen_width,
    uint32_t screen_height)
{
    StrongholdDisplayFit fit = { 0 };
    if (!stronghold_display_fit_compute(
            image_width, image_height, screen_width, screen_height, &fit))
        return;
    const float half_width = fit.half_width;
    const float half_height = fit.half_height;

    // Position x/y, then u/v; row zero of the TGX is mapped to the top of the quad.
    const float vertices[QUAD_VERTICES][QUAD_FLOATS] = {
        { -half_width,  half_height, 0.0f, 0.0f },
        {  half_width,  half_height, 1.0f, 0.0f },
        { -half_width, -half_height, 0.0f, 1.0f },
        { -half_width, -half_height, 0.0f, 1.0f },
        {  half_width,  half_height, 1.0f, 0.0f },
        {  half_width, -half_height, 1.0f, 1.0f }
    };
    uint32_t words[QUAD_VERTEX_BYTES / 4u];
    memcpy(words, vertices, sizeof(vertices));

    for (uint32_t i = 0; i < QUAD_VERTEX_BYTES / 4u; ++i)
        gpu_vertices[i] = words[i];

    xsdk_gpu_invalidate(xsdk_gpu_address(gpu_vertices), QUAD_VERTEX_BYTES);
}


static void write_quad_vertices_full(volatile uint32_t *gpu_vertices)
{
    const float vertices[QUAD_VERTICES][QUAD_FLOATS] = {
        { -1.0f,  1.0f, 0.0f, 0.0f },
        {  1.0f,  1.0f, 1.0f, 0.0f },
        { -1.0f, -1.0f, 0.0f, 1.0f },
        { -1.0f, -1.0f, 0.0f, 1.0f },
        {  1.0f,  1.0f, 1.0f, 0.0f },
        {  1.0f, -1.0f, 1.0f, 1.0f }
    };
    uint32_t words[QUAD_VERTEX_BYTES / 4u];
    memcpy(words, vertices, sizeof(vertices));

    for (uint32_t i = 0; i < QUAD_VERTEX_BYTES / 4u; ++i)
        gpu_vertices[i] = words[i];

    xsdk_gpu_invalidate(xsdk_gpu_address(gpu_vertices), QUAD_VERTEX_BYTES);
}

static bool draw_map_preview_mesh(
    const TgxRenderer *renderer,
    const StrongholdImage *image,
    const StrongholdMapGpuMesh *mesh)
{
    if (renderer == NULL || image == NULL || mesh == NULL ||
        !renderer->ready || !image->loaded ||
        mesh->vertices == NULL || mesh->indices == NULL ||
        mesh->vertex_count != STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT ||
        mesh->index_count != STRONGHOLD_MAP_PREVIEW_INDEX_COUNT)
        return false;

    const float full_uv_rect[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    xsdk_gpu_set_shaders(&renderer->vertex, &renderer->pixel);
    xsdk_built_shader_set_literals(&tgx_vert);
    xsdk_built_shader_set_literals(&tgx_frag);
    xsdk_gpu_set_vertex_constants(
        TGX_VERT_PUSH, full_uv_rect, TGX_VERT_PUSH_REGISTERS);
    xsdk_gpu_set_texture(
        TGX_FRAG_SAMPLER_0_0, &image->texture, &image->sampler);
    xsdk_gpu_set_vertices(
        0u, mesh->vertex_address, mesh->vertex_count * 16u);
    return stronghold_xenos_draw_indexed(
        mesh->index_address, mesh->index_count, true);
}

#if !defined(STRONGHOLD_K2_DEMO_ONLY) && defined(STRONGHOLD_ENABLE_EXPERIMENTAL_MAP_DIAMOND_PREVIEW)
static bool init_map_preview_mesh(
    StrongholdMapGpuMesh *gpu,
    const StrongholdImage *image,
    uint32_t screen_width,
    uint32_t screen_height)
{
    if (gpu == NULL || image == NULL || !image->loaded ||
        image->width != STRONGHOLD_MAP_PREVIEW_SIDE ||
        image->height != STRONGHOLD_MAP_PREVIEW_SIDE)
        return false;

    StrongholdMapMeshVertex *vertices = (StrongholdMapMeshVertex *)malloc(
        (size_t)STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT * sizeof(*vertices));
    uint32_t *indices = (uint32_t *)malloc(
        (size_t)STRONGHOLD_MAP_PREVIEW_INDEX_COUNT * sizeof(*indices));
    if (vertices == NULL || indices == NULL) {
        free(indices);
        free(vertices);
        return false;
    }

    StrongholdMapPreviewMeshResult result = {0};
    bool ready = stronghold_map_preview_mesh_build(
        image->width, image->height, screen_width, screen_height,
        vertices, STRONGHOLD_MAP_PREVIEW_VERTEX_COUNT,
        indices, STRONGHOLD_MAP_PREVIEW_INDEX_COUNT, &result);
    if (ready)
        ready = stronghold_map_gpu_create(
            gpu, result.vertex_count, result.index_count);
    if (ready)
        ready = stronghold_map_gpu_upload(
            gpu, vertices, result.vertex_count, indices, result.index_count,
            screen_width, screen_height);

    free(indices);
    free(vertices);
    if (!ready) {
        stronghold_map_gpu_destroy(gpu);
        return false;
    }

    xsdk_log_write(
        "MAP_MESH_READY tiles=%u vertices=%u indices=%u draws=4 "
        "half_tile_milli=%u,%u",
        (unsigned)result.tile_count,
        (unsigned)result.vertex_count,
        (unsigned)result.index_count,
        (unsigned)(result.half_tile_width * 1000.0f + 0.5f),
        (unsigned)(result.half_tile_height * 1000.0f + 0.5f));
    return true;
}
#endif

static void draw_frame(
    const TgxRenderer *renderer,
    const StrongholdImage *image,
    const StrongholdMapGpuMesh *map_mesh,
    bool draw_map_mesh,
    uint32_t address,
    uint32_t width,
    uint32_t height,
    const char *overlay,
    const float uv_rect[4],
    uint32_t clear_argb)
{
    xsdk_gpu_set_target(width, height);

    const bool map_drawn = draw_map_mesh &&
        draw_map_preview_mesh(renderer, image, map_mesh);
#if defined(STRONGHOLD_XENIA_PROFILE)
    static bool xenia_map_draw_logged;
    if (map_drawn && !xenia_map_draw_logged) {
        xsdk_log_write("XENIA_PROFILE_STAGE=MAP_MESH_DRAW_COMPLETE");
        xenia_map_draw_logged = true;
    }
#endif
    if (!map_drawn && image->loaded && renderer->ready) {
        xsdk_gpu_set_shaders(&renderer->vertex, &renderer->pixel);
        xsdk_built_shader_set_literals(&tgx_vert);
        xsdk_built_shader_set_literals(&tgx_frag);
        xsdk_gpu_set_vertex_constants(TGX_VERT_PUSH, uv_rect, TGX_VERT_PUSH_REGISTERS);
        xsdk_gpu_set_texture(TGX_FRAG_SAMPLER_0_0, &image->texture, &image->sampler);
        xsdk_gpu_set_vertices(0, xsdk_gpu_address(renderer->vertices), QUAD_VERTEX_BYTES);
        xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, QUAD_VERTICES);
    }

    // One colour per frame: this also exercises XSDK's Cyrillic-capable text atlas.
    xsdk_text_draw(24, 24, 1, TEXT_ARGB, overlay);
    xsdk_gpu_resolve(address, width, height, clear_argb);
}

static void release_renderer(TgxRenderer *renderer)
{
    if (renderer->vertices != NULL) {
        xsdk_gpu_free(renderer->vertices);
        renderer->vertices = NULL;
    }
    if (renderer->pixel.microcode != NULL)
        xsdk_shader_free(&renderer->pixel);
    if (renderer->vertex.microcode != NULL)
        xsdk_shader_free(&renderer->vertex);
    renderer->ready = false;
}

static void release_image(StrongholdImage *image)
{
    if (image->loaded) {
        xsdk_texture_free(&image->texture);
        if (!stronghold_texture_budget_release(
                &runtime_texture_budget, image->budget_bytes)) {
            xsdk_log_write(
                "texture budget accounting error: release=%u used=%u",
                (unsigned)image->budget_bytes,
                (unsigned)runtime_texture_budget.used_bytes);
        }
        image->budget_bytes = 0u;
        image->loaded = false;
    }
}

#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
static bool runtime_full_closure_poll_guest_frame(
    TgxRenderer *renderer,
    uint32_t screen_width,
    uint32_t screen_height,
    StrongholdImage *startup_image,
    StrongholdImage *map_preview_image,
    StrongholdImage *baked_atlas_image,
    StrongholdMapGpuMesh *map_preview_gpu,
    bool *map_preview_gpu_ready,
    bool *frame_received)
{
    if (frame_received != NULL)
        *frame_received = false;
    if (!runtime_full_closure_bootstrap_ready ||
        runtime_full_closure_frame_bridge.frame_ready_event == 0u)
        return true;

    static const int64_t frame_wait_100ns = -160000; /* 16 ms */
    const NTSTATUS wait_status = NtWaitForSingleObjectEx(
        runtime_full_closure_frame_bridge.frame_ready_event,
        USER_MODE, 0u, &frame_wait_100ns);
    if (wait_status == STATUS_TIMEOUT)
        return true;
    if (!NT_SUCCESS(wait_status)) {
        xsdk_log_write(
            "FULL_CLOSURE_DDRAW_FRAME=READY_WAIT_FAILED status=0x%08X",
            (unsigned)wait_status);
        __atomic_store_n(&runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
        (void)NtSetEvent(
            runtime_full_closure_frame_bridge.frame_consumed_event, NULL);
        return false;
    }

    StrongholdGuestFrameBridge *const bridge =
        &runtime_full_closure_frame_bridge;
    const uint32_t pixels_va = bridge->pixels_va;
    const uint32_t width = bridge->width;
    const uint32_t height = bridge->height;
    const uint32_t pitch = bridge->pitch;
    const uint32_t sequence =
        __atomic_load_n(&bridge->sequence, __ATOMIC_ACQUIRE);
    if (width == 0u || height == 0u ||
        width > STRONGHOLD_GUEST_FRAME_MAX_WIDTH ||
        height > STRONGHOLD_GUEST_FRAME_MAX_HEIGHT) {
        xsdk_log_write(
            "FULL_CLOSURE_DDRAW_FRAME=BAD_GEOMETRY size=%ux%u",
            (unsigned)width, (unsigned)height);
        __atomic_store_n(&runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
        (void)NtSetEvent(bridge->frame_consumed_event, NULL);
        return false;
    }

    const size_t rgba_bytes =
        (size_t)width * (size_t)height * 4u;
    if (rgba_bytes > runtime_full_closure_guest_rgba_capacity) {
        uint8_t *const replacement =
            (uint8_t *)realloc(runtime_full_closure_guest_rgba, rgba_bytes);
        if (replacement == NULL) {
            xsdk_log_write(
                "FULL_CLOSURE_DDRAW_FRAME=STAGING_ALLOC_FAILED bytes=%u",
                (unsigned)rgba_bytes);
            __atomic_store_n(
                &runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
            (void)NtSetEvent(bridge->frame_consumed_event, NULL);
            return false;
        }
        runtime_full_closure_guest_rgba = replacement;
        runtime_full_closure_guest_rgba_capacity = rgba_bytes;
    }

    size_t converted_bytes = 0u;
    const StrongholdGuestFrameResult convert_status =
        stronghold_guest_frame_rgb565_to_rgba8(
            &runtime_full_closure_bootstrap.memory,
            pixels_va, width, height, pitch,
            runtime_full_closure_guest_rgba,
            runtime_full_closure_guest_rgba_capacity,
            &converted_bytes);
    if (convert_status != STRONGHOLD_GUEST_FRAME_OK ||
        converted_bytes != rgba_bytes) {
        xsdk_log_write(
            "FULL_CLOSURE_DDRAW_FRAME=CONVERT_FAILED status=%u "
            "pixels=0x%08X size=%ux%u pitch=%u",
            (unsigned)convert_status, (unsigned)pixels_va,
            (unsigned)width, (unsigned)height, (unsigned)pitch);
        __atomic_store_n(
            &runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
        (void)NtSetEvent(bridge->frame_consumed_event, NULL);
        return false;
    }

    const NTSTATUS fence_status =
        xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
    if (!NT_SUCCESS(fence_status)) {
        xsdk_log_write(
            "FULL_CLOSURE_DDRAW_FRAME=PRE_UPLOAD_FENCE_FAILED status=0x%08X",
            (unsigned)fence_status);
        __atomic_store_n(
            &runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
        (void)NtSetEvent(bridge->frame_consumed_event, NULL);
        return false;
    }

    const bool first_guest_frame =
        !runtime_full_closure_guest_image.loaded;
    const bool size_changed =
        first_guest_frame ||
        runtime_full_closure_guest_image.width != width ||
        runtime_full_closure_guest_image.height != height;
    if (size_changed) {
        if (first_guest_frame) {
            /* The original game frame replaces all preview/startup textures.
             * Free their Xenos allocations before reserving the real surface. */
            if (startup_image != NULL)
                release_image(startup_image);
            if (map_preview_image != NULL)
                release_image(map_preview_image);
            if (baked_atlas_image != NULL)
                release_image(baked_atlas_image);
            if (map_preview_gpu != NULL) {
                stronghold_map_gpu_destroy(map_preview_gpu);
                if (map_preview_gpu_ready != NULL)
                    *map_preview_gpu_ready = false;
            }
        }
        release_image(&runtime_full_closure_guest_image);
        if (!upload_rgba_image(
                "guest:directdraw-rgb565",
                "Original Stronghold DirectDraw surface",
                width, height,
                runtime_full_closure_guest_rgba,
                converted_bytes,
                &runtime_full_closure_guest_image)) {
            xsdk_log_write(
                "FULL_CLOSURE_DDRAW_FRAME=TEXTURE_UPLOAD_FAILED size=%ux%u",
                (unsigned)width, (unsigned)height);
            __atomic_store_n(
                &runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
            (void)NtSetEvent(bridge->frame_consumed_event, NULL);
            return false;
        }
        if (renderer != NULL && renderer->vertices != NULL)
            write_quad_vertices(
                renderer->vertices, width, height,
                screen_width, screen_height);
        xsdk_log_write(
            "FULL_CLOSURE_DDRAW_FRAME=FIRST_FRAME sequence=%u "
            "guest_va=0x%08X size=%ux%u pitch=%u format=RGB565",
            (unsigned)sequence, (unsigned)pixels_va,
            (unsigned)width, (unsigned)height, (unsigned)pitch);
    } else {
        xsdk_texture_upload(
            &runtime_full_closure_guest_image.texture,
            0u, runtime_full_closure_guest_rgba, width * 4u);
        xsdk_gpu_invalidate(
            runtime_full_closure_guest_image.texture.address,
            runtime_full_closure_guest_image.texture.size_bytes);
    }

    /* The guest callback blocks on frame_consumed_event until the render
     * thread has copied the guest surface and completed the texture upload.
     * A missing success acknowledgement deadlocks the guest at its first
     * DirectDraw present, even though the frame was rendered successfully. */
    const NTSTATUS ack_status =
        NtSetEvent(bridge->frame_consumed_event, NULL);
    if (!NT_SUCCESS(ack_status)) {
        xsdk_log_write(
            "FULL_CLOSURE_DDRAW_FRAME=ACK_SIGNAL_FAILED status=0x%08X",
            (unsigned)ack_status);
        __atomic_store_n(
            &runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
        return false;
    }

    if (frame_received != NULL)
        *frame_received = true;
    return true;
}
#endif

static HANDLE runtime_fault_log_handle;

static void runtime_log_line(const char *level, const char *operation, uint32_t status)
{
    char record[192];
    const char *safe_level = level != NULL ? level : "EVENT";
    const char *safe_operation = operation != NULL ? operation : "(null)";
    const int length = snprintf(record, sizeof(record),
        "STRONGHOLD %s operation=%s status=0x%08X\r\n",
        safe_level, safe_operation, (unsigned)status);
    if (length < 0 || (size_t)length >= sizeof(record)) {
        xsdk_log_write("runtime log: record formatting failed");
        return;
    }

    xsdk_log_write("%.*s", length - 2, record);
    if (runtime_fault_log_handle == 0u)
        return;

    IO_STATUS_BLOCK io_status = { 0 };
    const NTSTATUS write_status = NtWriteFile(
        runtime_fault_log_handle, 0u, NULL, NULL, &io_status,
        record, (uint32_t)length, NULL);
    if (!NT_SUCCESS(write_status) || io_status.information != (uint32_t)length) {
        xsdk_log_write(
            "runtime log: NtWriteFile failed status=0x%08X written=%u expected=%u",
            (unsigned)write_status,
            (unsigned)io_status.information,
            (unsigned)length);
    }
}

static bool runtime_fault_log_open(void)
{
    static const char path[] = "device:\\storage\\StrongholdXbox360.log";
    static const uint64_t allocation_size = 64u * 1024u;
    const size_t path_bytes = sizeof(path) - 1u;
    if (path_bytes > UINT16_MAX - 1u)
        return false;

    const ANSI_STRING name = {
        .length = (uint16_t)path_bytes,
        .maximum_length = (uint16_t)(path_bytes + 1u),
        .pointer = path
    };
    const OBJECT_ATTRIBUTES attributes = {
        .root_directory = OB_DOS_DEVICES,
        .name = &name,
        .attributes = 0u
    };
    IO_STATUS_BLOCK io_status = { 0 };
    const NTSTATUS status = NtCreateFile(
        &runtime_fault_log_handle,
        GENERIC_WRITE | SYNCHRONIZE,
        &attributes, &io_status, &allocation_size,
        FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_OVERWRITE_IF,
        FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
    if (!NT_SUCCESS(status)) {
        runtime_fault_log_handle = 0u;
        xsdk_log_write("runtime log: NtCreateFile failed: 0x%08X", (unsigned)status);
        return false;
    }
    runtime_log_line("INFO", "TITLE_START", STATUS_SUCCESS);
    return true;
}

static bool runtime_fault_log_close(void)
{
    if (runtime_fault_log_handle == 0u)
        return true;
    const HANDLE handle = runtime_fault_log_handle;
    runtime_fault_log_handle = 0u;
    const NTSTATUS status = NtClose(handle);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("runtime log: NtClose failed: 0x%08X", (unsigned)status);
        return false;
    }
    return true;
}

static bool runtime_fault_log_write_record(const char *record, uint32_t length)
{
    if (runtime_fault_log_handle == 0u || record == NULL || length == 0u)
        return false;
    IO_STATUS_BLOCK io_status = { 0 };
    const NTSTATUS status = NtWriteFile(
        runtime_fault_log_handle, 0u, NULL, NULL, &io_status,
        record, length, NULL);
    return NT_SUCCESS(status) && io_status.information == length;
}

/* Exception path bypasses the normal logger and its critical section. */
static void runtime_crash_log_line(const char *operation, uint32_t value)
{
    char record[192];
    const int length = snprintf(
        record, sizeof(record),
        "STRONGHOLD CRASH operation=%s status=0x%08X\r\n",
        operation != NULL ? operation : "(null)", (unsigned)value);
    if (length <= 0 || (size_t)length >= sizeof(record))
        return;
    (void)runtime_fault_log_write_record(record, (uint32_t)length);
}

static int32_t runtime_unhandled_exception_filter(
    StrongholdExceptionPointers *exception_info)
{
    if (exception_info == NULL ||
        exception_info->exception_record == 0u ||
        exception_info->context_record == 0u) {
        runtime_crash_log_line("EXCEPTION_CONTEXT_INVALID", STATUS_UNSUCCESSFUL);
        return STRONGHOLD_EXCEPTION_CONTINUE_SEARCH;
    }

    const StrongholdExceptionRecord *record =
        (const StrongholdExceptionRecord *)(uintptr_t)exception_info->exception_record;
    const StrongholdPpcContextPrefix *context =
        (const StrongholdPpcContextPrefix *)(uintptr_t)exception_info->context_record;

    runtime_crash_log_line("UNHANDLED_EXCEPTION", record->exception_code);
    runtime_crash_log_line("EXCEPTION_ADDRESS", record->exception_address);
    runtime_crash_log_line("IAR", context->iar);
    runtime_crash_log_line("LR", context->lr);
    runtime_crash_log_line("SP", (uint32_t)context->gpr[1]);
    runtime_crash_log_line("GPR3", (uint32_t)context->gpr[3]);
    runtime_crash_log_line("GPR4", (uint32_t)context->gpr[4]);
    runtime_crash_log_line("GPR5", (uint32_t)context->gpr[5]);
    runtime_crash_log_line("GPR31", (uint32_t)context->gpr[31]);

    uint32_t parameter_count = record->number_parameters;
    if (parameter_count > 4u)
        parameter_count = 4u;
    for (uint32_t i = 0u; i < parameter_count; ++i) {
        char operation[32];
        const int length = snprintf(
            operation, sizeof(operation), "EXCEPTION_INFO_%u", (unsigned)i);
        if (length > 0 && (size_t)length < sizeof(operation))
            runtime_crash_log_line(operation, record->exception_information[i]);
    }

    if (runtime_fault_log_handle != 0u) {
        IO_STATUS_BLOCK io_status = { 0 };
        const NTSTATUS flush_status =
            NtFlushBuffersFile(runtime_fault_log_handle, &io_status);
        if (!NT_SUCCESS(flush_status))
            runtime_crash_log_line("CRASH_LOG_FLUSH_FAILED", (uint32_t)flush_status);
    }
    return STRONGHOLD_EXCEPTION_CONTINUE_SEARCH;
}

/* Title-owned memory telemetry: startup baseline plus periodic Xenia/soak samples. */
static bool runtime_memory_profile_sample(const char *phase)
{
    MM_QUERY_STATISTICS_RESULT memory = { .size = sizeof(memory) };
    const NTSTATUS status = MmQueryStatistics(&memory);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("PERF_MEMORY_QUERY_FAIL phase=%s status=0x%08X",
                       phase != NULL ? phase : "unknown", (unsigned)status);
        return false;
    }

    xsdk_log_write(
        "PERF_MEMORY_SAMPLE phase=%s title_physical_bytes=%llu title_heap_bytes=%llu "
        "xenos_texture_bytes=%u xenos_texture_peak_bytes=%u texture_budget_bytes=%u",
        phase != NULL ? phase : "unknown",
        (unsigned long long)memory.title.physical_pages * 4096u,
        (unsigned long long)memory.title.heap_pages * 4096u,
        (unsigned)runtime_texture_budget.used_bytes,
        (unsigned)runtime_texture_budget.peak_bytes,
        (unsigned)STRONGHOLD_RUNTIME_TEXTURE_BUDGET_BYTES);
    return true;
}

#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
extern uint32_t stronghold_hd_full_closure_anchor(void);
#endif

int main(void)
{
    /*
     * Install the process-wide exception filter independently of storage.
     * device:/storage is only a best-effort crash-log sink, never a condition
     * for registering the handler or starting the title.
     */
    (void)SetUnhandledExceptionFilter(runtime_unhandled_exception_filter);
    const bool fault_log_ready = runtime_fault_log_open();
    if (fault_log_ready) {
        runtime_log_line("INFO", "CRASH_HANDLER_REGISTERED_XAM_7D4", STATUS_SUCCESS);
    } else {
        xsdk_log_write("crash handler registered; persistent crash log unavailable");
    }
    xsdk_log_write("Stronghold Xbox 360 port: native XEX2 / Xenos renderer / XAM input.");

#if defined(STRONGHOLD_XENIA_PROFILE)
    NTSTATUS status = STATUS_SUCCESS;
    xsdk_log_write("XENIA_PROFILE_MODE=OFFSCREEN_XENOS width=1280 height=720 display=none");
#else
    NTSTATUS status = xsdk_splash_show(SPLASH_MS);
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: splash returned 0x%08X", (unsigned)status);
#endif

    status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
        runtime_log_line("FATAL", "xsdk_gpu_open", (uint32_t)status);
        (void)runtime_fault_log_close();
        return 1;
    }

    uint64_t startup_start_us = 0u;
    if (!stronghold_monotonic_time_us(&startup_start_us)) {
        xsdk_log_write("FATAL: CLOCK_MONOTONIC unavailable");
        (void)xsdk_gpu_close();
        (void)runtime_fault_log_close();
        return 1;
    }
    xsdk_log_write("PERF_CLOCK source=CLOCK_MONOTONIC");

    status = xsdk_text_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_text_open failed: 0x%08X", (unsigned)status);
        runtime_log_line("FATAL", "xsdk_text_open", (uint32_t)status);
        (void)xsdk_gpu_close();
        (void)runtime_fault_log_close();
        return 1;
    }

    const StrongholdAssetProbe assets = stronghold_asset_probe();
    StrongholdImage image = { 0 };
    StrongholdImage map_preview_image = { 0 };
    StrongholdImage baked_atlas_image = { 0 };
    StrongholdMapGpuMesh map_preview_gpu = { 0 };
    bool map_preview_gpu_ready = false;
#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)
    StrongholdMapWorld runtime_map_world = { 0 };
#endif
    uint8_t *runtime_map_world_storage = NULL;
    TgxRenderer renderer = { 0 };

#if defined(STRONGHOLD_K2_DEMO_ONLY)
    // Keep references to fallback loaders so their shared decoder code remains
    // warning-clean; K2 deliberately boots directly into the GM1 tile view.
    if (false) {
        load_startup_image(&image);
        (void)load_first_map_preview(&map_preview_image, NULL, NULL);
    }
    (void)load_runtime_gm1_tileset(&baked_atlas_image);
    xsdk_log_write(
        "K2: standalone pre-baked GM1 atlas viewer; source=%s; no runtime GM1/TGX decoder",
        baked_atlas_image.loaded ? baked_atlas_image.path : "(SHBE atlas not found)");
#elif defined(STRONGHOLD_K3_MAP_ONLY)
    // K3 remains a preview-only viewer; gameplay-world retention is disabled.
    if (false) {
        load_startup_image(&image);
        (void)load_baked_tile_atlas(&baked_atlas_image);
    }
    (void)load_first_map_preview_profiled(&map_preview_image, NULL, NULL);
    xsdk_log_write("K3: preview-only; source=%s; no gameplay layer semantics",
                   map_preview_image.loaded ? map_preview_image.path : "(no MAP preview)");
#elif defined(STRONGHOLD_XENIA_PROFILE)
    /*
     * Prefer an actual Stronghold MAP preview whenever the original data tree
     * is mounted. The generated checkerboard is a telemetry-only fallback and
     * is never reported as gameplay/map acceptance.
     */
    if (false) {
        load_startup_image(&image);
        (void)load_baked_tile_atlas(&baked_atlas_image);
    }
    const bool original_map_ready =
        load_first_map_preview_profiled(
            &map_preview_image, &runtime_map_world,
            &runtime_map_world_storage);
    if (original_map_ready) {
        xsdk_log_write("XENIA_PROFILE_FIXTURE=ORIGINAL_MAP_PREVIEW status=READY");
    } else {
        const bool fixture_ready = load_xenia_profile_fixture(&image);
        xsdk_log_write(
            "XENIA_PROFILE_FIXTURE=GENERATED_DIAGNOSTIC_ONLY status=%s",
            fixture_ready ? "READY" : "FAILED");
    }
#else
#if defined(STRONGHOLD_MISSION1_BOOT)
    /* Mission 1 is the primary boot target. Startup artwork is retained only
     * as a fallback if the mission MAP is unavailable. */
    (void)audit_runtime_gm1_registry();
    (void)load_first_map_preview_profiled(
        &map_preview_image, &runtime_map_world,
        &runtime_map_world_storage);
    if (!map_preview_image.loaded)
        load_startup_image(&image);
    (void)load_baked_tile_atlas(&baked_atlas_image);
#else
    load_startup_image(&image);
    /* Populate the metadata catalog before MAP section 1002 is inspected. */
    (void)audit_runtime_gm1_registry();
    (void)load_first_map_preview_profiled(
        &map_preview_image, &runtime_map_world,
        &runtime_map_world_storage);
    (void)load_baked_tile_atlas(&baked_atlas_image);
#endif
#endif
    uint32_t baked_atlas_page_count = 1u;
    if (baked_atlas_image.loaded) {
        if (!stronghold_baked_atlas_count_pages(
                baked_atlas_path_exists, NULL, &baked_atlas_page_count)) {
            baked_atlas_page_count = 1u;
            xsdk_log_write("GM1 atlas: page sequence invalid or exceeds %u pages",
                           (unsigned)STRONGHOLD_BAKED_ATLAS_MAX_PAGES);
        } else {
            xsdk_log_write("GM1 atlas: discovered %u contiguous SHBE pages",
                           (unsigned)baked_atlas_page_count);
        }
    }
    uint32_t baked_atlas_page_index = 0u;

#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
    runtime_full_closure_renderer_ready =
        init_tgx_renderer(&renderer);
    if (!runtime_full_closure_renderer_ready) {
        xsdk_log_write(
            "FULL_CLOSURE_XENOS_RENDERER=FAIL; original PE boot is blocked");
        release_renderer(&renderer);
        release_image(&image);
        release_image(&map_preview_image);
        release_image(&baked_atlas_image);
    }
#else
    if ((image.loaded || map_preview_image.loaded || baked_atlas_image.loaded) &&
        !init_tgx_renderer(&renderer)) {
        release_renderer(&renderer);
        release_image(&image);
        release_image(&map_preview_image);
        release_image(&baked_atlas_image);
    }
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
    xsdk_log_write(
        "XENIA_PROFILE_RENDERER=%s",
        renderer.ready && (image.loaded || map_preview_image.loaded)
            ? "TEXTURED_QUAD_READY" : "TEXTURED_QUAD_UNAVAILABLE");
#endif

    uint32_t width = 0;
    uint32_t height = 0;
#if defined(STRONGHOLD_XENIA_PROFILE)
    width = 1280u;
    height = 720u;
    status = stronghold_xenia_present_open(&xenia_present_state, width, height)
        ? STATUS_SUCCESS : STATUS_NO_MEMORY;
#else
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
#endif
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_present_open failed: 0x%08X", (unsigned)status);
        release_renderer(&renderer);
        release_image(&image);
        release_image(&map_preview_image);
        release_image(&baked_atlas_image);
        free(runtime_map_world_storage);
        runtime_map_world_storage = NULL;
#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)
        runtime_map_world = (StrongholdMapWorld){ 0 };
#endif
        stronghold_map_gm1_scene_store_clear(&runtime_map_gm1_scene);
        stronghold_map_gm1_catalog_free(&runtime_gm1_catalog);
        xsdk_text_close();
        (void)xsdk_gpu_close();
        runtime_log_line("FATAL", "xsdk_present_open", (uint32_t)status);
        (void)runtime_fault_log_close();
        return 1;
    }

    (void)load_russian_text_runtime();
#if defined(STRONGHOLD_MISSION1_BOOT)
    xsdk_log_write(
        "MISSION1_BOOT: campaign=MILITARY mission=1 map=mission1.map");
    xsdk_log_write(
        "MISSION1_BOOT: map_world=%s",
        runtime_map_world.loaded ? "READY" : "UNAVAILABLE");
#endif

#if !defined(STRONGHOLD_K2_DEMO_ONLY) && defined(STRONGHOLD_ENABLE_EXPERIMENTAL_MAP_DIAMOND_PREVIEW)
    if (map_preview_image.loaded) {
        const uint64_t map_mesh_start_us = runtime_time_us();
        map_preview_gpu_ready = init_map_preview_mesh(
            &map_preview_gpu, &map_preview_image, width, height);
        xsdk_log_write(
            "PERF_MAP_MESH_BUILD elapsed_us=%llu ready=%u",
            (unsigned long long)(runtime_time_us() - map_mesh_start_us),
            (unsigned)map_preview_gpu_ready);
        if (!map_preview_gpu_ready)
            xsdk_log_write("MAP_MESH_FALLBACK: rendering square preview texture");
    }
#else
    if (map_preview_image.loaded) {
        map_preview_gpu_ready = false;
        xsdk_log_write(
            "MAP_PREVIEW_RENDER_MODE=SOURCEHOLD_200x200_PALETTE_BITMAP; "
            "experimental isometric pixel-diamond transform disabled");
    }
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
    xsdk_log_write(
        "DISPLAY_PROFILE render=%ux%u output=none mode=OFFSCREEN_XENOS",
        (unsigned)width, (unsigned)height);
#else
    VIDEO_MODE output_mode = { 0 };
    VdQueryVideoMode(&output_mode);
    const bool output_1080p =
        output_mode.display_width >= 1920u &&
        output_mode.display_height >= 1080u &&
        output_mode.is_interlaced == 0u;
    const char *const output_label = output_1080p ? "1080P_PROGRESSIVE" :
        (output_mode.display_height >= 1080u ? "1080I_OR_INTERLACED" :
         (output_mode.display_height >= 720u ? "720P_OR_HD" : "SD_OR_KERNEL"));
    xsdk_log_write(
        "DISPLAY_PROFILE render=%ux%u output=%ux%u mode=%s widescreen=%u "
        "path=XSDK_720P_XENOS_SCALER",
        (unsigned)width, (unsigned)height,
        (unsigned)output_mode.display_width, (unsigned)output_mode.display_height,
        output_label, (unsigned)output_mode.is_widescreen);
#endif
    xsdk_log_write("PERF_STARTUP elapsed_us=%llu",
                   (unsigned long long)(runtime_time_us() - startup_start_us));

#if defined(STRONGHOLD_K2_DEMO_ONLY)
    bool show_map_preview = false;
    bool show_baked_atlas = baked_atlas_image.loaded;
#elif defined(STRONGHOLD_K3_MAP_ONLY)
    bool show_map_preview = map_preview_image.loaded;
    bool show_baked_atlas = false;
#else
#if defined(STRONGHOLD_MISSION1_BOOT)
    bool show_map_preview = map_preview_image.loaded;
    bool show_baked_atlas = false;
#else
    bool show_map_preview = !image.loaded && map_preview_image.loaded;
    bool show_baked_atlas =
        !image.loaded && !map_preview_image.loaded && baked_atlas_image.loaded;
#endif
#endif
    StrongholdCamera camera_state = { 0 };
    stronghold_camera_zoom_reset(&camera_state);
    if (baked_atlas_image.loaded) {
        const int32_t max_camera_x =
            (int32_t)baked_atlas_image.width -
            (int32_t)camera_view_extent(width, baked_atlas_image.width, camera_state.zoom_q16);
        const int32_t max_camera_y =
            (int32_t)baked_atlas_image.height -
            (int32_t)camera_view_extent(height, baked_atlas_image.height, camera_state.zoom_q16);
        stronghold_camera_center(&camera_state, max_camera_x, max_camera_y);
    }

    const StrongholdImage *active_image = show_baked_atlas ? &baked_atlas_image :
        (show_map_preview ? &map_preview_image : &image);
    if (active_image->loaded && renderer.ready) {
        if (show_baked_atlas)
            write_quad_vertices_full(renderer.vertices);
        else
            write_quad_vertices(renderer.vertices, active_image->width, active_image->height, width, height);
    }

    /* The longest diagnostic overlay can exceed 512 bytes when Russian
     * mission/menu lines are populated; keep snprintf truncation impossible. */
    char overlay[1024];
    build_overlay(overlay, sizeof(overlay), &assets, active_image);
    if (show_baked_atlas)
        append_baked_atlas_page_label(
            overlay, sizeof(overlay), baked_atlas_page_index, baked_atlas_page_count);

    xsdk_log_write(
        "assets: data=%s core-folders=%u/6",
        assets.data_dir_found ? "found" : "missing",
        (unsigned)assets.core_dirs_found);
    xsdk_log_write(
        "assets: stronghold.mlb=%s entries=%u sample=%s",
        asset_status(assets.mlb_found, assets.mlb_valid),
        (unsigned)assets.mlb_entries,
        assets.mlb_preview[0] != '\0' ? assets.mlb_preview : "(none)");
    xsdk_log_write(
        "assets: sh.tex=%s sections=%u strings=%u sample=%s",
        asset_status(assets.tex_found, assets.tex_valid),
        (unsigned)assets.tex_sections,
        (unsigned)assets.tex_strings,
        assets.tex_preview[0] != '\0' ? assets.tex_preview : "(none)");

    xsdk_log_write(
#if defined(STRONGHOLD_K2_DEMO_ONLY)
        "K2: display=%ux%u; GM1 baked atlas=%s; Back=exit",
#elif defined(STRONGHOLD_K3_MAP_ONLY)
        "K3: display=%ux%u; MAP preview=%s; Back=exit",
#else
        "probe: display=%ux%u; active image=%s; Y=GM1-atlas X=map; Back=exit",
#endif
        (unsigned)width,
        (unsigned)height,
        active_image->loaded ? active_image->path : "(not found)");

#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
    StrongholdFrameProfile frame_profile;
    stronghold_frame_profile_init(&frame_profile, runtime_time_us());
    XsdkGpuStats previous_gpu_stats = {0};
    xsdk_gpu_stats(&previous_gpu_stats);
#if !defined(STRONGHOLD_XENIA_PROFILE)
    XsdkPresentStats previous_present_stats = {0};
    xsdk_present_stats(&previous_present_stats);
#endif
#endif
#if defined(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS) && !defined(STRONGHOLD_XENIA_PROFILE)
    StrongholdGpuFrameProfiler gpu_frame_profiler = {0};
    runtime_gpu_frame_profile_open(&gpu_frame_profiler);
#endif
    xsdk_log_write("XENIA_PROFILE_STAGE=FRAME_LOOP_READY");
    (void)runtime_memory_profile_sample("start");
    uint64_t last_memory_sample_us = runtime_time_us();
    bool input_seen = false;
#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)
#if defined(STRONGHOLD_DIAGNOSTIC_INPUT)
    bool y_was_down = false;
    bool x_was_down = false;
    bool b_was_down = false;
#endif
    StrongholdGamepadState v6_gamepad = {0};
    StrongholdPadCommands v6_commands;
    StrongholdPadCommandOutput v6_output = {0};
    uint32_t v6_input_frame = 0u;
    stronghold_pad_commands_init(
        &v6_commands, STRONGHOLD_PAD_CONTEXT_IDLE);
    v6_gamepad.cursor_x_fp = (int32_t)(width / 2u) * 65536;
    v6_gamepad.cursor_y_fp = (int32_t)(height / 2u) * 65536;
#endif
#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY) || defined(STRONGHOLD_DIAGNOSTIC_INPUT)
    bool atlas_previous_was_down = false;
    bool atlas_next_was_down = false;
    bool a_was_down = false;
#endif
    /* Start XAM's Guide/dialog notifications before the first input frame. */
    bool system_ui_open = xsdk_system_ui_open();
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
    bool guest_host_input_active = false;
#endif
    xsdk_log_write("XAM_SYSTEM_UI_LISTENER_READY open=%u", (unsigned)system_ui_open);
    bool running = true;
    bool runtime_fault = false;
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
    if (!run_experimental_full_closure_pe_boot()) {
        xsdk_log_write(
            "FATAL: full-closure PE guest thread could not be initialized; diagnostic fallback disabled");
        runtime_fault = true;
        running = false;
    } else {
        const uint32_t linked_guest_functions =
            stronghold_hd_full_closure_anchor();
        xsdk_log_write(
            "PCRECOMP_FULL_CLOSURE_REGISTERED functions=%u",
            (unsigned)linked_guest_functions);
    }
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
    bool xenia_first_begin_logged = false;
    bool xenia_first_draw_logged = false;
    bool xenia_first_end_logged = false;
#endif
    while (running) {
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
        if (!pump_experimental_full_closure_pe_boot()) {
            runtime_fault = true;
            running = false;
            break;
        }
        if (__atomic_load_n(
                &runtime_full_closure_process_exited, __ATOMIC_ACQUIRE) != 0u) {
            running = false;
            break;
        }
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
        const uint64_t frame_start_us = runtime_time_us();
#endif
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
        const uint64_t input_stage_start_us = runtime_time_us();
#endif
        uint32_t clear = CLEAR_ARGB;
        INPUT_STATE input = { 0 };

        /* XAM owns Guide/dialog navigation; never route those frames into RTS commands. */
        system_ui_open = xsdk_system_ui_open();
        const bool controller_sample_available =
            !system_ui_open &&
            XamInputGetState(0, 0, &input) == ERROR_SUCCESS;
        if (controller_sample_available) {
            input_seen = true;
#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)
            /* Convert the physical XAM/XInput sample once; every contextual
             * command and axis uses the same V6 normalized sample. */
            StrongholdGamepadSample v6_sample = {
                .left_x = input.gamepad.thumb_lx,
                .left_y = input.gamepad.thumb_ly,
                .right_x = input.gamepad.thumb_rx,
                .right_y = input.gamepad.thumb_ry,
                .left_trigger = input.gamepad.left_trigger,
                .right_trigger = input.gamepad.right_trigger
            };
            const uint16_t v6_raw_buttons = input.gamepad.buttons;
            if ((v6_raw_buttons & INPUT_GAMEPAD_A) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_A;
            if ((v6_raw_buttons & INPUT_GAMEPAD_B) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_B;
            if ((v6_raw_buttons & INPUT_GAMEPAD_X) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_X;
            if ((v6_raw_buttons & INPUT_GAMEPAD_Y) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_Y;
            if ((v6_raw_buttons & INPUT_GAMEPAD_BACK) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_BACK;
            if ((v6_raw_buttons & 0x0010u) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_START;
            if ((v6_raw_buttons & 0x0100u) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_LB;
            if ((v6_raw_buttons & 0x0200u) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_RB;
            if ((v6_raw_buttons & 0x0080u) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_R3;
            if ((v6_raw_buttons & 0x0001u) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_DPAD_UP;
            if ((v6_raw_buttons & 0x0002u) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_DPAD_DOWN;
            if ((v6_raw_buttons & 0x0004u) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_DPAD_LEFT;
            if ((v6_raw_buttons & 0x0008u) != 0u)
                v6_sample.buttons |= STRONGHOLD_PAD_DPAD_RIGHT;

            ++v6_input_frame;
            const bool v6_zoom_owns_right_y =
                stronghold_pad_commands_will_consume_right_y(
                    &v6_commands, v6_input_frame, &v6_sample);
            int32_t v6_camera_max_x = 0;
            int32_t v6_camera_max_y = 0;
            if (active_image != NULL && active_image->loaded) {
                const uint32_t v6_view_width = camera_view_extent(
                    width, active_image->width, camera_state.zoom_q16);
                const uint32_t v6_view_height = camera_view_extent(
                    height, active_image->height, camera_state.zoom_q16);
                v6_camera_max_x = (int32_t)(active_image->width - v6_view_width);
                v6_camera_max_y = (int32_t)(active_image->height - v6_view_height);
            }
            const int32_t v6_camera_max_x_fp =
                v6_camera_max_x > (INT32_MAX / 65536)
                    ? INT32_MAX : v6_camera_max_x * 65536;
            const int32_t v6_camera_max_y_fp =
                v6_camera_max_y > (INT32_MAX / 65536)
                    ? INT32_MAX : v6_camera_max_y * 65536;
            const int64_t v6_camera_x_fp = (int64_t)camera_state.x * 65536;
            const int64_t v6_camera_y_fp = (int64_t)camera_state.y * 65536;
            v6_gamepad.camera_x_fp = v6_camera_x_fp > INT32_MAX
                ? INT32_MAX : (v6_camera_x_fp < 0 ? 0 : (int32_t)v6_camera_x_fp);
            v6_gamepad.camera_y_fp = v6_camera_y_fp > INT32_MAX
                ? INT32_MAX : (v6_camera_y_fp < 0 ? 0 : (int32_t)v6_camera_y_fp);
            /* Shoulder buttons are reserved for saved groups in V8.
             * Camera speed is independent of group selection. */
            const int32_t v6_camera_speed_fp = 4 * 65536;
            stronghold_gamepad_update_masked(
                &v6_gamepad, &v6_sample, width, height,
                8 * 65536, v6_camera_speed_fp,
                v6_camera_max_x_fp, v6_camera_max_y_fp,
                v6_zoom_owns_right_y);

            stronghold_pad_commands_update(
                &v6_commands, &v6_gamepad, v6_input_frame, 0u,
                &v6_sample, &v6_output);

#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
            if (runtime_full_closure_bootstrap_ready &&
                __atomic_load_n(&runtime_full_closure_faulted, __ATOMIC_ACQUIRE) == 0u &&
                __atomic_load_n(&runtime_full_closure_process_exited, __ATOMIC_ACQUIRE) == 0u) {
                StrongholdWin32HleContext *const guest =
                    &runtime_full_closure_bootstrap.runtime.context;
                if (stronghold_gamepad_win32_apply(
                        guest, &v6_sample, &v6_gamepad, &v6_output))
                    guest_host_input_active = true;
            }
#endif

            camera_state.x = v6_gamepad.camera_x_fp >> 16;
            camera_state.y = v6_gamepad.camera_y_fp >> 16;
            if ((v6_output.actions & STRONGHOLD_ACTION_ZOOM_FINE) != 0u)
                stronghold_camera_zoom_step(
                    &camera_state, v6_output.zoom_axis_q1000, 512);
            if ((v6_output.actions & STRONGHOLD_ACTION_ZOOM_CYCLE) != 0u)
                stronghold_camera_zoom_step(&camera_state, 1000, 8192);
            if (((v6_output.actions & STRONGHOLD_ACTION_CENTER_CAMERA) != 0u ||
                 (v6_output.actions & STRONGHOLD_ACTION_RESET) != 0u) &&
                active_image != NULL && active_image->loaded)
                stronghold_camera_center_on_screen_point(
                    &camera_state,
                    v6_gamepad.cursor_x_fp >> 16,
                    v6_gamepad.cursor_y_fp >> 16,
                    width, height, v6_camera_max_x, v6_camera_max_y);
            if (v6_output.actions != 0u) {
                xsdk_log_write(
                    "V8_PAD frame=%u actions=0x%08X context=%u group=%u "
                    "zoom=%u focus=%d,%d RTS_HOST=NOT_ATTACHED",
                    (unsigned)v6_input_frame,
                    (unsigned)v6_output.actions,
                    (unsigned)v6_output.context,
                    (unsigned)v6_output.selected_group,
                    (unsigned)v6_output.zoom_level,
                    (int)(v6_gamepad.cursor_x_fp >> 16),
                    (int)(v6_gamepad.cursor_y_fp >> 16));
            }
#endif
#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY) || defined(STRONGHOLD_DIAGNOSTIC_INPUT)
            /* Diagnostic viewers may exit with Back; gameplay reserves it for V8 map/objectives. */
            if ((input.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0)
                running = false;
#endif

#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY)
            const bool a_down = (input.gamepad.buttons & INPUT_GAMEPAD_A) != 0;
#elif defined(STRONGHOLD_DIAGNOSTIC_INPUT)
            const bool y_down = (input.gamepad.buttons & INPUT_GAMEPAD_Y) != 0;
            const bool x_down = (input.gamepad.buttons & INPUT_GAMEPAD_X) != 0;
            const bool a_down = (input.gamepad.buttons & INPUT_GAMEPAD_A) != 0;
            const bool b_down = (input.gamepad.buttons & INPUT_GAMEPAD_B) != 0;
#endif
#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY)
            const bool toggle_terrain = false;
            const bool toggle_map = false;
            const bool show_startup = false;
            const bool recenter_camera = a_down && !a_was_down && baked_atlas_image.loaded;
#elif defined(STRONGHOLD_DIAGNOSTIC_INPUT)
            const bool toggle_terrain = y_down && !y_was_down && baked_atlas_image.loaded;
            const bool toggle_map = x_down && !x_was_down && map_preview_image.loaded;
            const bool show_startup = b_down && !b_was_down && image.loaded;
            const bool recenter_camera = a_down && !a_was_down && baked_atlas_image.loaded;
#else
            const bool toggle_terrain = false;
            const bool toggle_map = false;
            const bool show_startup = false;
            const bool recenter_camera = false;
#endif
#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY) || defined(STRONGHOLD_DIAGNOSTIC_INPUT)
            const uint16_t atlas_buttons = input.gamepad.buttons;
            const uint16_t atlas_previous_mask = (uint16_t)(0x0100u | 0x0004u);
            const uint16_t atlas_next_mask = (uint16_t)(0x0100u | 0x0008u);
            const bool atlas_previous_down =
                (atlas_buttons & atlas_previous_mask) == atlas_previous_mask;
            const bool atlas_next_down =
                (atlas_buttons & atlas_next_mask) == atlas_next_mask;
            const bool atlas_previous_pressed =
                atlas_previous_down && !atlas_previous_was_down;
            const bool atlas_next_pressed =
                atlas_next_down && !atlas_next_was_down;
            const bool atlas_page_chord_down =
                show_baked_atlas && baked_atlas_page_count > 1u &&
                (atlas_previous_down || atlas_next_down);
            atlas_previous_was_down = atlas_previous_down;
            atlas_next_was_down = atlas_next_down;
#else
            const bool atlas_page_chord_down = false;
#endif

            if (toggle_terrain || toggle_map || show_startup) {
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
                const uint64_t asset_switch_wait_start_us = runtime_time_us();
#endif
                const NTSTATUS fence_status = xsdk_gpu_wait(
                    xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
                const uint64_t asset_switch_wait_end_us = runtime_time_us();
                if (asset_switch_wait_end_us >= asset_switch_wait_start_us) {
                    stronghold_frame_profile_stage_record(
                        &frame_profile, STRONGHOLD_FRAME_STAGE_GPU_WAIT,
                        asset_switch_wait_end_us - asset_switch_wait_start_us);
                }
#endif
                if (NT_SUCCESS(fence_status)) {
                    if (toggle_terrain) {
                        show_baked_atlas = !show_baked_atlas;
                        if (show_baked_atlas)
                            show_map_preview = false;
                        else if (!image.loaded && map_preview_image.loaded)
                            show_map_preview = true;
                    } else if (toggle_map) {
                        show_map_preview = !show_map_preview;
                        if (show_map_preview)
                            show_baked_atlas = false;
                        else if (!image.loaded && baked_atlas_image.loaded)
                            show_baked_atlas = true;
                    } else {
                        show_baked_atlas = false;
                        show_map_preview = false;
                    }

                    active_image = show_baked_atlas ? &baked_atlas_image :
                        (show_map_preview ? &map_preview_image : &image);
                    if (active_image->loaded && renderer.ready) {
                        if (show_baked_atlas)
                            write_quad_vertices_full(renderer.vertices);
                        else
                            write_quad_vertices(
                                renderer.vertices,
                                active_image->width,
                                active_image->height,
                                width,
                                height);
                    }
                    build_overlay(overlay, sizeof(overlay), &assets, active_image);
                    if (show_baked_atlas)
                        append_baked_atlas_page_label(
                            overlay, sizeof(overlay), baked_atlas_page_index, baked_atlas_page_count);
                    xsdk_log_write(
                        "asset view: %s",
                        show_baked_atlas ? "GM1 ATLAS" :
                        (show_map_preview ? "MAP PREVIEW" : "STARTUP ART"));
                } else {
                    xsdk_log_write(
                        "asset view: GPU fence wait failed: 0x%08X",
                        (unsigned)fence_status);
                }
            }
#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY) || defined(STRONGHOLD_DIAGNOSTIC_INPUT)
            if (show_baked_atlas && baked_atlas_page_count > 1u &&
                (atlas_previous_pressed || atlas_next_pressed)) {
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
                const uint64_t page_wait_start_us = runtime_time_us();
#endif
                const NTSTATUS page_fence = xsdk_gpu_wait(
                    xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
                const uint64_t page_wait_end_us = runtime_time_us();
                if (page_wait_end_us >= page_wait_start_us) {
                    stronghold_frame_profile_stage_record(
                        &frame_profile, STRONGHOLD_FRAME_STAGE_GPU_WAIT,
                        page_wait_end_us - page_wait_start_us);
                }
#endif
                if (!NT_SUCCESS(page_fence)) {
                    xsdk_log_write("GM1 atlas: page switch fence failed: 0x%08X",
                                   (unsigned)page_fence);
                } else {
                    const uint32_t next_page = atlas_next_pressed
                        ? (baked_atlas_page_index + 1u) % baked_atlas_page_count
                        : (baked_atlas_page_index + baked_atlas_page_count - 1u) %
                          baked_atlas_page_count;
                    StrongholdImage replacement = { 0 };
                    if (load_baked_tile_atlas_page(next_page, &replacement)) {
                        release_image(&baked_atlas_image);
                        baked_atlas_image = replacement;
                        baked_atlas_page_index = next_page;
                        active_image = &baked_atlas_image;

                        const uint32_t view_width = camera_view_extent(
                            width, baked_atlas_image.width, camera_state.zoom_q16);
                        const uint32_t view_height = camera_view_extent(
                            height, baked_atlas_image.height, camera_state.zoom_q16);
                        const int32_t max_x =
                            (int32_t)(baked_atlas_image.width - view_width);
                        const int32_t max_y =
                            (int32_t)(baked_atlas_image.height - view_height);
                        stronghold_camera_center(&camera_state, max_x, max_y);
                        if (renderer.ready)
                            write_quad_vertices_full(renderer.vertices);

                        build_overlay(overlay, sizeof(overlay), &assets, active_image);
                        append_baked_atlas_page_label(
                            overlay, sizeof(overlay),
                            baked_atlas_page_index, baked_atlas_page_count);
                        xsdk_log_write("GM1 atlas: page %u/%u loaded from %s",
                                       (unsigned)(baked_atlas_page_index + 1u),
                                       (unsigned)baked_atlas_page_count,
                                       baked_atlas_image.path);
                    } else {
                        release_image(&replacement);
                        xsdk_log_write("GM1 atlas: failed to load SHBE page %u",
                                       (unsigned)next_page);
                    }
                }
            }
#endif

#if defined(STRONGHOLD_DIAGNOSTIC_INPUT)
            y_was_down = y_down;
            x_was_down = x_down;
            b_was_down = b_down;
#endif
#if defined(STRONGHOLD_K2_DEMO_ONLY) || defined(STRONGHOLD_K3_MAP_ONLY) || defined(STRONGHOLD_DIAGNOSTIC_INPUT)
            a_was_down = a_down;
#endif

            if (show_baked_atlas) {
                const uint32_t view_width = camera_view_extent(
                    width, baked_atlas_image.width, camera_state.zoom_q16);
                const uint32_t view_height = camera_view_extent(
                    height, baked_atlas_image.height, camera_state.zoom_q16);
                const int32_t max_x = (int32_t)(baked_atlas_image.width - view_width);
                const int32_t max_y = (int32_t)(baked_atlas_image.height - view_height);
                if (recenter_camera)
                    stronghold_camera_center(&camera_state, max_x, max_y);

                /* V6 owns production D-pad input exclusively. Atlas paging is
                 * compiled only into diagnostic/viewer targets. */
                if (atlas_page_chord_down) {
                    camera_state.x = camera_state.x < 0 ? 0 :
                        (camera_state.x > max_x ? max_x : camera_state.x);
                    camera_state.y = camera_state.y < 0 ? 0 :
                        (camera_state.y > max_y ? max_y : camera_state.y);
                }
            }
        }
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
        else if (guest_host_input_active &&
                 runtime_full_closure_bootstrap_ready) {
            stronghold_gamepad_win32_release(
                &runtime_full_closure_bootstrap.runtime.context);
            guest_host_input_active = false;
            xsdk_log_write(
                "XAM_INPUT_NEUTRALIZED reason=%s",
                system_ui_open ? "system_ui_open" : "controller_unavailable");
        }
#endif

#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
        const uint64_t input_stage_end_us = runtime_time_us();
        if (input_stage_end_us >= input_stage_start_us) {
            stronghold_frame_profile_stage_record(
                &frame_profile, STRONGHOLD_FRAME_STAGE_INPUT,
                input_stage_end_us - input_stage_start_us);
        }
        const uint64_t prepare_stage_start_us = input_stage_end_us;
#endif

        if (!running)
            break;

#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
        bool guest_frame_ack_pending = false;
        if (!runtime_full_closure_poll_guest_frame(
                &renderer, width, height,
                &image, &map_preview_image, &baked_atlas_image,
                &map_preview_gpu, &map_preview_gpu_ready,
                &guest_frame_ack_pending)) {
            runtime_fault = true;
            running = false;
            break;
        }
#endif

#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
        const uint64_t prepare_stage_end_us = runtime_time_us();
        if (prepare_stage_end_us >= prepare_stage_start_us) {
            stronghold_frame_profile_stage_record(
                &frame_profile, STRONGHOLD_FRAME_STAGE_PREPARE,
                prepare_stage_end_us - prepare_stage_start_us);
        }
        const uint64_t present_begin_start_us = prepare_stage_end_us;
#endif
        uint32_t address = 0;
#if defined(STRONGHOLD_XENIA_PROFILE)
        status = stronghold_xenia_present_begin(
            &xenia_present_state, &address, BEGIN_TIMEOUT_MS)
            ? STATUS_SUCCESS : STATUS_IO_TIMEOUT;
#else
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
#endif
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("probe: xsdk_present_begin failed: 0x%08X", (unsigned)status);
            runtime_log_line("FATAL", "xsdk_present_begin", (uint32_t)status);
            runtime_fault = true;
            break;
        }
#if defined(STRONGHOLD_XENIA_PROFILE)
        if (!xenia_first_begin_logged) {
            xsdk_log_write("XENIA_PROFILE_STAGE=FIRST_BEGIN_OK");
            xenia_first_begin_logged = true;
        }
#endif

#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
        const uint64_t present_begin_end_us = runtime_time_us();
        if (present_begin_end_us >= present_begin_start_us) {
            stronghold_frame_profile_stage_record(
                &frame_profile, STRONGHOLD_FRAME_STAGE_PRESENT_BEGIN,
                present_begin_end_us - present_begin_start_us);
        }
#endif
        float uv_rect[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
        const bool draw_guest_frame =
            runtime_full_closure_guest_image.loaded;
        const StrongholdImage *const frame_image = draw_guest_frame
            ? &runtime_full_closure_guest_image : active_image;
        const bool frame_draw_map =
            !draw_guest_frame && show_map_preview && map_preview_gpu_ready;
        const char *const frame_overlay = draw_guest_frame
            ? "STRONGHOLD HD 1.11 / ORIGINAL PC GUEST / XENOS DIRECTDRAW"
            : overlay;
#else
        const StrongholdImage *const frame_image = active_image;
        const bool frame_draw_map =
            show_map_preview && map_preview_gpu_ready;
        const char *const frame_overlay = overlay;
#endif
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
        if (!draw_guest_frame && show_baked_atlas &&
            baked_atlas_image.loaded) {
#else
        if (show_baked_atlas && baked_atlas_image.loaded) {
#endif
            const uint32_t view_width = camera_view_extent(
                width, baked_atlas_image.width, camera_state.zoom_q16);
            const uint32_t view_height = camera_view_extent(
                height, baked_atlas_image.height, camera_state.zoom_q16);
            uint32_t source_x = (uint32_t)camera_state.x;
            uint32_t source_y = (uint32_t)camera_state.y;
            const uint32_t max_x = baked_atlas_image.width - view_width;
            const uint32_t max_y = baked_atlas_image.height - view_height;
            if (source_x > max_x) source_x = max_x;
            if (source_y > max_y) source_y = max_y;
            uv_rect[0] = (float)source_x / (float)baked_atlas_image.width;
            uv_rect[1] = (float)source_y / (float)baked_atlas_image.height;
            uv_rect[2] = (float)(source_x + view_width) / (float)baked_atlas_image.width;
            uv_rect[3] = (float)(source_y + view_height) / (float)baked_atlas_image.height;
        }
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
        const uint64_t draw_stage_start_us = runtime_time_us();
#endif
#if defined(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS) && !defined(STRONGHOLD_XENIA_PROFILE)
        runtime_gpu_frame_profile_begin(&gpu_frame_profiler);
#endif
        draw_frame(&renderer, frame_image, &map_preview_gpu,
                   frame_draw_map,
                   address, width, height, frame_overlay, uv_rect, clear);
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
        const uint64_t draw_stage_end_us = runtime_time_us();
        if (draw_stage_end_us >= draw_stage_start_us) {
            stronghold_frame_profile_stage_record(
                &frame_profile, STRONGHOLD_FRAME_STAGE_DRAW,
                draw_stage_end_us - draw_stage_start_us);
        }
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
        if (!xenia_first_draw_logged) {
            xsdk_log_write("XENIA_PROFILE_STAGE=FIRST_DRAW_COMPLETE");
            xenia_first_draw_logged = true;
        }
#endif
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
        const uint64_t present_end_start_us = runtime_time_us();
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
        if (!stronghold_xenia_present_end(&xenia_present_state)) {
            xsdk_log_write("probe: Xenia offscreen present end failed");
            runtime_log_line("FATAL", "xenia_present_end", STATUS_UNSUCCESSFUL);
            runtime_fault = true;
            break;
        }
        if (!xenia_first_end_logged) {
            xsdk_log_write("XENIA_PROFILE_STAGE=FIRST_END_OK");
            xenia_first_end_logged = true;
        }
#else
        xsdk_present_end();
#endif
#if defined(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS) && !defined(STRONGHOLD_XENIA_PROFILE)
        runtime_gpu_frame_profile_end(&gpu_frame_profiler);
        runtime_gpu_frame_profile_collect(&gpu_frame_profiler);
#endif
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
        const uint64_t present_end_end_us = runtime_time_us();
        if (present_end_end_us >= present_end_start_us) {
            stronghold_frame_profile_stage_record(
                &frame_profile, STRONGHOLD_FRAME_STAGE_PRESENT_END,
                present_end_end_us - present_end_start_us);
        }
#endif

#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
        if (guest_frame_ack_pending) {
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
            const uint64_t guest_frame_wait_start_us = runtime_time_us();
#endif
            const NTSTATUS guest_frame_fence =
                xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
            const uint64_t guest_frame_wait_end_us = runtime_time_us();
            if (guest_frame_wait_end_us >= guest_frame_wait_start_us) {
                stronghold_frame_profile_stage_record(
                    &frame_profile, STRONGHOLD_FRAME_STAGE_GPU_WAIT,
                    guest_frame_wait_end_us - guest_frame_wait_start_us);
            }
#endif
            const NTSTATUS guest_frame_ack = NtSetEvent(
                runtime_full_closure_frame_bridge.frame_consumed_event, NULL);
            if (!NT_SUCCESS(guest_frame_fence) ||
                !NT_SUCCESS(guest_frame_ack)) {
                xsdk_log_write(
                    "FULL_CLOSURE_DDRAW_FRAME=ACK_FAILED fence=0x%08X event=0x%08X",
                    (unsigned)guest_frame_fence, (unsigned)guest_frame_ack);
                __atomic_store_n(
                    &runtime_full_closure_faulted, 1u, __ATOMIC_RELEASE);
                runtime_fault = true;
                running = false;
                break;
            }
        }
#endif

#if defined(STRONGHOLD_XENIA_PROFILE)
        xenia_profile_pace_frame(frame_start_us);
#endif
        const uint64_t frame_now_us = runtime_time_us();
#if defined(STRONGHOLD_ENABLE_FRAME_PROFILE)
        StrongholdFrameReport frame_report;
        if (stronghold_frame_profile_record(&frame_profile, frame_now_us, &frame_report)) {
            xsdk_log_write(
                "PERF_FRAME_WINDOW frames=%u elapsed_us=%llu fps_milli=%llu "
                "avg_frame_us=%u p50_frame_us=%u p95_frame_us=%u p99_frame_us=%u "
                "max_frame_us=%u freezes_gt_50ms=%u",
                (unsigned)frame_report.frames,
                (unsigned long long)frame_report.elapsed_us,
                (unsigned long long)frame_report.fps_milli,
                (unsigned)frame_report.average_frame_us,
                (unsigned)frame_report.median_frame_us,
                (unsigned)frame_report.p95_frame_us,
                (unsigned)frame_report.p99_frame_us,
                (unsigned)frame_report.max_frame_us,
                (unsigned)frame_report.freezes_gt_50ms);
            for (uint32_t stage = 0u;
                 stage < STRONGHOLD_FRAME_STAGE_COUNT; ++stage) {
                const StrongholdFrameStageReport *const stage_report =
                    &frame_report.stages[stage];
                if (stage_report->samples == 0u)
                    continue;
                xsdk_log_write(
                    "PERF_FRAME_STAGE name=%s samples=%u avg_us=%u p50_us=%u p95_us=%u p99_us=%u max_us=%u",
                    stronghold_frame_stage_name((StrongholdFrameStage)stage),
                    (unsigned)stage_report->samples,
                    (unsigned)stage_report->average_us,
                    (unsigned)stage_report->median_us,
                    (unsigned)stage_report->p95_us,
                    (unsigned)stage_report->p99_us,
                    (unsigned)stage_report->max_us);
            }

            XsdkGpuStats current_gpu_stats = {0};
            xsdk_gpu_stats(&current_gpu_stats);
            const uint64_t gpu_dwords =
                current_gpu_stats.dwords - previous_gpu_stats.dwords;
            const uint32_t gpu_kicks =
                current_gpu_stats.kicks - previous_gpu_stats.kicks;
            const uint32_t gpu_waits =
                current_gpu_stats.waits - previous_gpu_stats.waits;
            const uint64_t gpu_waited_us =
                current_gpu_stats.waited_us - previous_gpu_stats.waited_us;
            const uint32_t gpu_swaps =
                current_gpu_stats.swaps - previous_gpu_stats.swaps;
            const uint32_t gpu_system_draws =
                current_gpu_stats.system_draws - previous_gpu_stats.system_draws;
            xsdk_log_write(
                "PERF_GPU_WINDOW dwords=%llu dwords_per_frame=%llu kicks=%u waits=%u waited_us=%llu "
                "swaps=%u system_draws=%u pending_swap_fences=%u",
                (unsigned long long)gpu_dwords,
                (unsigned long long)(gpu_dwords / frame_report.frames),
                (unsigned)gpu_kicks,
                (unsigned)gpu_waits,
                (unsigned long long)gpu_waited_us,
                (unsigned)gpu_swaps,
                (unsigned)gpu_system_draws,
                (unsigned)(current_gpu_stats.swap_fence - current_gpu_stats.swap_fence_landed));
            previous_gpu_stats = current_gpu_stats;

#if !defined(STRONGHOLD_XENIA_PROFILE)
            XsdkPresentStats current_present_stats = {0};
            xsdk_present_stats(&current_present_stats);
            xsdk_log_write(
                "PERF_PRESENT_WINDOW vblanks=%u flips=%u missed=%u late=%u longest_wait_us_since_open=%u "
                "system_frames=%u first_late_vblank_since_open=%u first_late_line_since_open=%u",
                (unsigned)(current_present_stats.vblanks - previous_present_stats.vblanks),
                (unsigned)(current_present_stats.flips - previous_present_stats.flips),
                (unsigned)(current_present_stats.missed - previous_present_stats.missed),
                (unsigned)(current_present_stats.late - previous_present_stats.late),
                (unsigned)current_present_stats.longest_wait_us,
                (unsigned)(current_present_stats.system_frames - previous_present_stats.system_frames),
                (unsigned)current_present_stats.first_late_vblank,
                (unsigned)current_present_stats.first_late_line);
            previous_present_stats = current_present_stats;
#endif
#if defined(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS) && !defined(STRONGHOLD_XENIA_PROFILE)
            uint32_t gpu_samples = 0u;
            uint32_t gpu_average_us = 0u;
            uint32_t gpu_max_us = 0u;
            uint32_t gpu_dropped = 0u;
            runtime_gpu_frame_profile_window(
                &gpu_frame_profiler, &gpu_samples,
                &gpu_average_us, &gpu_max_us, &gpu_dropped);
            xsdk_log_write(
                "PERF_GPU_TIME_WINDOW samples=%u avg_us=%u max_us=%u dropped=%u",
                (unsigned)gpu_samples, (unsigned)gpu_average_us,
                (unsigned)gpu_max_us, (unsigned)gpu_dropped);
#endif
        }
#endif

        /* 15-second cadence gives the 45-second Xenia canary multiple RSS observations. */
        if (frame_now_us >= last_memory_sample_us &&
            frame_now_us - last_memory_sample_us >= 15000000u) {
            (void)runtime_memory_profile_sample("periodic");
            last_memory_sample_us = frame_now_us;
        }
    }

#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
    close_experimental_full_closure_pe_boot();
#endif
#if defined(STRONGHOLD_XENIA_PROFILE)
    if (!stronghold_xenia_present_close(&xenia_present_state)) {
        xsdk_log_write("probe: Xenia offscreen present close/fence failed");
        runtime_log_line("FATAL", "xenia_present_close", STATUS_UNSUCCESSFUL);
        runtime_fault = true;
    }
#else
    xsdk_present_close();
#endif
    const NTSTATUS fence_status = xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
    if (!NT_SUCCESS(fence_status)) {
        xsdk_log_write("probe: final GPU fence wait failed: 0x%08X", (unsigned)fence_status);
        runtime_log_line("FATAL", "xsdk_gpu_wait_final", (uint32_t)fence_status);
        runtime_fault = true;
    }
#if defined(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS) && !defined(STRONGHOLD_XENIA_PROFILE)
    runtime_gpu_frame_profile_close(&gpu_frame_profiler, NT_SUCCESS(fence_status));
#endif

    stronghold_map_gpu_destroy(&map_preview_gpu);
    close_russian_text_runtime();
    stronghold_map_gm1_scene_store_clear(&runtime_map_gm1_scene);
    stronghold_map_gm1_catalog_free(&runtime_gm1_catalog);
    free(runtime_map_world_storage);
    runtime_map_world_storage = NULL;
#if !defined(STRONGHOLD_K2_DEMO_ONLY) && !defined(STRONGHOLD_K3_MAP_ONLY)
    runtime_map_world = (StrongholdMapWorld){ 0 };
#endif
    release_renderer(&renderer);
    release_image(&image);
    release_image(&map_preview_image);
    release_image(&baked_atlas_image);
#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
    release_image(&runtime_full_closure_guest_image);
    if (!runtime_full_closure_bootstrap_initialized) {
        free(runtime_full_closure_guest_rgba);
        runtime_full_closure_guest_rgba = NULL;
        runtime_full_closure_guest_rgba_capacity = 0u;
    }
#endif
    xsdk_text_close();

    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_gpu_close failed: 0x%08X", (unsigned)status);
        runtime_log_line("FATAL", "xsdk_gpu_close", (uint32_t)status);
        runtime_fault = true;
    }

    xsdk_log_write("probe: controller state %s; finished", input_seen ? "received" : "not received");
    runtime_log_line(runtime_fault ? "ERROR" : "INFO",
                     runtime_fault ? "TITLE_EXIT_WITH_ERRORS" : "TITLE_EXIT",
                     runtime_fault ? STATUS_UNSUCCESSFUL : STATUS_SUCCESS);
    const bool log_closed = runtime_fault_log_close();
    return (!runtime_fault && log_closed && NT_SUCCESS(fence_status) && NT_SUCCESS(status)) ? 0 : 1;
}