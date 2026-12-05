#ifndef STRONGHOLD_WIN32_HLE_H
#define STRONGHOLD_WIN32_HLE_H

#include <stdbool.h>
#include <stdint.h>

#include "guest_memory.h"
#include "guest_heap.h"
#include "recomp_cpu.h"

typedef struct {
    StrongholdGuestMemory *memory;
    uint32_t last_error;
    StrongholdGuestHeap *process_heap;
    uint32_t process_heap_handle;
} StrongholdWin32HleContext;

#define STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION UINT32_C(0xC0000005)

bool stronghold_win32_hle_context_init(
    StrongholdWin32HleContext *context,
    StrongholdGuestMemory *memory);
bool stronghold_win32_hle_attach_process_heap(
    StrongholdWin32HleContext *context,
    StrongholdGuestHeap *heap,
    uint32_t guest_handle);

/* Minimal stdcall-compatible Kernel32 HLE entry points.
 * Install their guest stub VAs in the import table and dispatch table. */
void stronghold_win32_hle_get_last_error(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_set_last_error(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_get_process_heap(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_free(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_realloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_heap_size(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_virtual_alloc(StrongholdX86CpuState *cpu);
void stronghold_win32_hle_virtual_free(StrongholdX86CpuState *cpu);

#endif
