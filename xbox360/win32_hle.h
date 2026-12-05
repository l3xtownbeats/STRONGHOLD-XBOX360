#ifndef STRONGHOLD_WIN32_HLE_H
#define STRONGHOLD_WIN32_HLE_H

#include <stdbool.h>
#include <stdint.h>

#include "guest_memory.h"
#include "guest_heap.h"
#include "recomp_cpu.h"

enum {
    STRONGHOLD_WIN32_HLE_MAX_PRIVATE_HEAPS = 4,
    STRONGHOLD_WIN32_HLE_PRIVATE_HEAP_BLOCKS = 64
};

typedef struct {
    StrongholdGuestHeap heap;
    StrongholdGuestHeapBlock blocks[STRONGHOLD_WIN32_HLE_PRIVATE_HEAP_BLOCKS];
    uint32_t handle;
    uint32_t arena_address;
    uint32_t arena_size;
    bool active;
} StrongholdWin32HlePrivateHeap;

enum {
    STRONGHOLD_WIN32_HLE_TLS_SLOTS = 64,
    STRONGHOLD_WIN32_HLE_TLS_THREADS = 16
};

typedef struct {
    uint32_t thread_id;
    uint32_t last_error;
    uint32_t values[STRONGHOLD_WIN32_HLE_TLS_SLOTS];
    bool active;
} StrongholdWin32HleTlsThread;

typedef struct {
    uint32_t guest_address;
    uint32_t owner_thread_id;
    uint32_t recursion_count;
    bool active;
} StrongholdWin32HleCriticalSection;

typedef void (*StrongholdWin32HleYield)(void *user);

typedef struct {
    StrongholdGuestMemory *memory;
    uint32_t last_error;
    StrongholdGuestHeap *process_heap;
    uint32_t process_heap_handle;
    StrongholdWin32HlePrivateHeap private_heaps[STRONGHOLD_WIN32_HLE_MAX_PRIVATE_HEAPS];
    bool tls_used[STRONGHOLD_WIN32_HLE_TLS_SLOTS];
    StrongholdWin32HleTlsThread tls_threads[STRONGHOLD_WIN32_HLE_TLS_THREADS];
    StrongholdWin32HleCriticalSection critical_sections[64];
    StrongholdWin32HleYield yield;
    void *yield_user;
} StrongholdWin32HleContext;

#define STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION UINT32_C(0xC0000005)

bool stronghold_win32_hle_context_init(
    StrongholdWin32HleContext *context,
    StrongholdGuestMemory *memory);
bool stronghold_win32_hle_attach_process_heap(
    StrongholdWin32HleContext *context,
    StrongholdGuestHeap *heap,
    uint32_t guest_handle);
void stronghold_win32_hle_set_yield(
    StrongholdWin32HleContext *context,
    StrongholdWin32HleYield yield,
    void *user);

/* Implemented stdcall-compatible Kernel32 HLE entry points. Coverage is
 * intentionally incomplete; install only implemented stubs in the import
 * table and dispatch table, leaving all other imports unresolved. */
void stronghold_win32_hle_get_last_error(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_last_error(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_process_heap(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_create(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_destroy(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_tls_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_tls_free(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_tls_get_value(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_tls_set_value(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_current_thread_id(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_current_process_id(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_interlocked_increment(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_interlocked_decrement(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_interlocked_exchange(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_initialize_critical_section(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_delete_critical_section(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_enter_critical_section(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_leave_critical_section(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_free(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_realloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_size(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_virtual_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_virtual_free(StrongholdX86CpuState *cpu);

#endif
