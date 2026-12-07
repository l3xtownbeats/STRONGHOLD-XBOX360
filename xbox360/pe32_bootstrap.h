#ifndef STRONGHOLD_PE32_BOOTSTRAP_H
#define STRONGHOLD_PE32_BOOTSTRAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "guest_address_space.h"
#include "guest_memory.h"
#include "recomp_cpu.h"
#include "win32_hle_runtime.h"

typedef enum {
    STRONGHOLD_PE32_BOOTSTRAP_OK = 0,
    STRONGHOLD_PE32_BOOTSTRAP_INVALID,
    STRONGHOLD_PE32_BOOTSTRAP_MEMORY,
    STRONGHOLD_PE32_BOOTSTRAP_ADDRESS_SPACE,
    STRONGHOLD_PE32_BOOTSTRAP_IMAGE,
    STRONGHOLD_PE32_BOOTSTRAP_IMPORTS_UNRESOLVED,
    STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE,
    STRONGHOLD_PE32_BOOTSTRAP_PROCESS_EXITED
} StrongholdPe32BootstrapStatus;

enum {
    STRONGHOLD_PE32_BOOTSTRAP_GUEST_ARENA_SIZE = 0x04000000u,
    STRONGHOLD_PE32_BOOTSTRAP_STACK_BASE = 0x03000000u,
    STRONGHOLD_PE32_BOOTSTRAP_STACK_SIZE = 0x00100000u,
    STRONGHOLD_PE32_BOOTSTRAP_IMPORT_STUB_BASE = STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
    STRONGHOLD_PE32_BOOTSTRAP_IMPORT_STUB_STRIDE = STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE,
    STRONGHOLD_PE32_BOOTSTRAP_STDIN_HANDLE = 0xE0000100u,
    STRONGHOLD_PE32_BOOTSTRAP_STDOUT_HANDLE = 0xE0000104u,
    STRONGHOLD_PE32_BOOTSTRAP_STDERR_HANDLE = 0xE0000108u
};

typedef struct {
    uint8_t *guest_arena;
    size_t guest_arena_size;
    StrongholdGuestMemory memory;
    StrongholdGuestAddressSpace address_space;
    StrongholdWin32HleRuntime runtime;
    StrongholdPe32Image image;
    StrongholdX86CpuState cpu;
    StrongholdPe32Import unresolved_imports[STRONGHOLD_PE32_MAX_IMPORTS];
    size_t unresolved_count;
    bool image_loaded;
    bool imports_resolved;
    bool cpu_attached;
    bool startup_slice_registered;
    bool full_closure_registered;
    bool execution_ready;
} StrongholdPe32Bootstrap;

bool stronghold_pe32_bootstrap_init(
    StrongholdPe32Bootstrap *bootstrap);

void stronghold_pe32_bootstrap_destroy(
    StrongholdPe32Bootstrap *bootstrap);

StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_load(
    StrongholdPe32Bootstrap *bootstrap,
    const uint8_t *pe32_bytes,
    size_t pe32_size);

/* Seed one verified synthetic KERNEL32 export into an original-PE cache slot
 * before entrypoint execution. The returned VA is the registered guest
 * dispatch address from the synthetic PE export image, never a raw x86 VA. */
StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_seed_kernel32_export(
    StrongholdPe32Bootstrap *bootstrap,
    const char *export_name,
    uint32_t guest_cache_slot_va,
    uint32_t *function_guest_va);

/* Seed an original CRT static-lock pointer table from a PE-verified layout.
 * Each enabled table entry receives the next 24-byte guest CRITICAL_SECTION
 * in the reserved pool, matching the original CRT's 0x0053F62B loop. */
StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_seed_static_critical_sections(
    StrongholdPe32Bootstrap *bootstrap,
    uint32_t table_guest_va,
    uint32_t pool_guest_va,
    uint32_t entry_count,
    uint32_t table_entry_stride,
    uint64_t expected_enabled_mask,
    uint32_t *seeded_count);

StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_register_function(
    StrongholdPe32Bootstrap *bootstrap,
    uint32_t guest_va,
    StrongholdRecompFunction function);

/* Executes one already-translated guest dispatch entry. This never interprets
 * raw x86 bytes; the address must have a registered lifted/recompiled target. */
StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_step(
    StrongholdPe32Bootstrap *bootstrap);

/* Dispatches at most max_steps guest functions and returns the number executed.
 * STRONGHOLD_PE32_BOOTSTRAP_OK means the budget was consumed without a guest fault. */
StrongholdPe32BootstrapStatus stronghold_pe32_bootstrap_run_steps(
    StrongholdPe32Bootstrap *bootstrap,
    uint32_t max_steps,
    uint32_t *steps_executed);

uint32_t stronghold_pe32_bootstrap_entry_point(
    const StrongholdPe32Bootstrap *bootstrap);

uint32_t stronghold_pe32_bootstrap_stack_pointer(
    const StrongholdPe32Bootstrap *bootstrap);

#endif
