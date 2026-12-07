#ifndef STRONGHOLD_WIN32_HLE_RUNTIME_H
#define STRONGHOLD_WIN32_HLE_RUNTIME_H

#include <stdbool.h>
#include <stddef.h>

#include "win32_hle.h"
#include "win32_hle_registry.h"
#include "clock_hle.h"
#include "pe32_loader.h"
#include "guest_module_registry.h"

typedef enum {
    STRONGHOLD_WIN32_HLE_RUNTIME_OK = 0,
    STRONGHOLD_WIN32_HLE_RUNTIME_INVALID,
    STRONGHOLD_WIN32_HLE_RUNTIME_REGISTRY_ERROR
} StrongholdWin32HleRuntimeResult;

/* Fixed-capacity host-side runtime. It owns no guest pointers or allocations;
 * the guest image and memory arena remain caller-owned. */
enum {
    STRONGHOLD_WIN32_HLE_RUNTIME_EXPORTS =
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS + 9,
    /* 185 source imports plus room for runtime modules and future HLE. */
    STRONGHOLD_WIN32_HLE_RUNTIME_MAX_IMPORT_BINDINGS = 256,
    /* Full zero-TODO closure contains >1500 lifted entry points plus HLE. */
    STRONGHOLD_WIN32_HLE_RUNTIME_MAX_DISPATCH_ENTRIES = 4096,
    STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_COUNT = 6u,
    STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_BASE = 0x01800000u,
    STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_BASE = 0x02000000u,
    STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_SIZE = 16u * 1024u * 1024u,
    STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_BLOCKS = 256u,
    STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_HANDLE = 0xE0000001u,
    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_BYTES = 0x1000u,
    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_EXCEPTION_LIST_OFFSET = 0x00u,
    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_BASE_OFFSET = 0x04u,
    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_LIMIT_OFFSET = 0x08u,
    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_SELF_OFFSET = 0x18u,
    STRONGHOLD_WIN32_HLE_RUNTIME_TIB_EXCEPTION_CHAIN_END = UINT32_MAX
};

typedef struct {
    StrongholdWin32HleContext context;
    StrongholdClockHleGuestDispatcher timer_dispatcher;
    StrongholdWin32ImportBinding import_storage[
        STRONGHOLD_WIN32_HLE_RUNTIME_MAX_IMPORT_BINDINGS];
    StrongholdWin32ImportTable imports;
    StrongholdGuestModule modules[STRONGHOLD_GUEST_MODULE_MAX_COUNT];
    StrongholdGuestModuleRegistry module_registry;
    StrongholdPe32Image builtin_module_images[
        STRONGHOLD_WIN32_HLE_RUNTIME_SYNTHETIC_MODULE_COUNT];
    bool builtin_modules_installed;
    StrongholdRecompEntry dispatch_storage[
        STRONGHOLD_WIN32_HLE_RUNTIME_MAX_DISPATCH_ENTRIES];
    StrongholdRecompDispatch dispatch;
    StrongholdGuestHeap process_heap;
    StrongholdGuestHeapBlock process_heap_blocks[
        STRONGHOLD_WIN32_HLE_RUNTIME_PROCESS_HEAP_BLOCKS];
    bool process_heap_initialized;
    /* One main guest-thread NT_TIB page. Additional guest threads need
     * independent TIBs before multi-threaded SEH can be enabled. */
    uint32_t tib_guest_va;
    uint32_t tib_stack_base;
    uint32_t tib_stack_limit;
    bool tib_initialized;
    bool tib_address_reserved;
    bool tib_stack_bounds_initialized;
    bool initialized;
} StrongholdWin32HleRuntime;

StrongholdWin32HleRuntimeResult stronghold_win32_hle_runtime_init(
    StrongholdWin32HleRuntime *runtime,
    StrongholdGuestMemory *memory,
    uint32_t guest_stub_base,
    uint32_t guest_stub_stride);

/* Map a PE32 image into the caller's guest address space and bind its imports
 * using this runtime's explicit export registry. On unresolved imports the
 * PE mapping/reservation is retained so the caller can audit and retry. */
StrongholdGuestModuleResult stronghold_win32_hle_runtime_register_module(
    StrongholdWin32HleRuntime *runtime,
    const char *module_name,
    const StrongholdPe32Image *image);

/* Reserve, build and register guest-readable PE32 export images for the five
 * resident Win32 modules before the original executable's custom PE walker runs.
 * This publishes real guest image bases through GetModuleHandleA/LoadLibraryA. */
StrongholdWin32HleRuntimeResult stronghold_win32_hle_runtime_install_builtin_modules(
    StrongholdWin32HleRuntime *runtime,
    StrongholdGuestAddressSpace *address_space);

StrongholdPe32LoadResult stronghold_win32_hle_runtime_load_image(
    StrongholdWin32HleRuntime *runtime,
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGuestAddressSpace *address_space,
    StrongholdPe32Image *image,
    size_t *unresolved_index);

/* Enumerate all unresolved imports from an already mapped PE image. The
 * output buffer is caller-owned; FULL reports the required unresolved count. */
StrongholdWin32ImportResult stronghold_win32_hle_runtime_audit_image_imports(
    StrongholdWin32HleRuntime *runtime,
    const StrongholdPe32Image *image,
    StrongholdPe32Import *unresolved_imports,
    size_t unresolved_capacity,
    size_t *unresolved_count);

/* All imports are resolved before any IAT slot is changed. Unsupported
 * imports return UNRESOLVED and preserve every IAT slot. */
/* Byte-verified fixups for the original PE32's delay-import slots. */
bool stronghold_win32_hle_runtime_patch_stronghold_delayed_imports(
    StrongholdWin32HleRuntime *runtime,const StrongholdPe32Image *image);

StrongholdWin32ImportResult stronghold_win32_hle_runtime_bind_image(
    StrongholdWin32HleRuntime *runtime,
    const StrongholdPe32Image *image,
    size_t *unresolved_index);

StrongholdWin32ImportResult stronghold_win32_hle_runtime_bind_imports(
    StrongholdWin32HleRuntime *runtime,
    const StrongholdPe32Import *imports,
    size_t import_count,
    size_t *unresolved_index);

/* Register one recovered/lifted guest function into the shared bounded
 * dispatch table. Duplicate HLE or game guest VAs are rejected. */
StrongholdRecompDispatchResult stronghold_win32_hle_runtime_register_guest_function(
    StrongholdWin32HleRuntime *runtime,
    uint32_t guest_va,
    StrongholdRecompFunction function);

bool stronghold_win32_hle_runtime_attach_process_heap(
    StrongholdWin32HleRuntime *runtime);

/* Initialize/reserve the main-thread guest NT_TIB. The normal PE-load
 * path passes its address-space registry; unit-test-only CPU attachment may
 * use the bounded arena fallback without a registry. */
bool stronghold_win32_hle_runtime_attach_tib(
    StrongholdWin32HleRuntime *runtime,
    StrongholdGuestAddressSpace *address_space);

/* Set verified, reserved main-thread stack bounds in NT_TIB. StackBase is
 * the exclusive upper end; StackLimit is the lower end of the committed stack.
 * The caller owns reservation/commitment of this range. */
bool stronghold_win32_hle_runtime_set_stack_bounds(
    StrongholdWin32HleRuntime *runtime,
    uint32_t stack_base,
    uint32_t stack_limit);

bool stronghold_win32_hle_runtime_attach_cpu(
    StrongholdWin32HleRuntime *runtime,
    StrongholdX86CpuState *cpu);

/* Call from the future guest scheduler/main loop to deliver due WinMM timer
 * callbacks through the runtime's translated guest dispatch table. */
bool stronghold_win32_hle_runtime_pump_timers(
    StrongholdWin32HleRuntime *runtime,
    size_t *callbacks_dispatched);

#endif
