#ifndef STRONGHOLD_CLOCK_HLE_H
#define STRONGHOLD_CLOCK_HLE_H

#include <stdbool.h>
#include <stdint.h>

#include "win32_hle.h"
#include "win32_imports.h"
#include "recomp_dispatch.h"

typedef struct {
    uint32_t get_tick_count;
    uint32_t query_performance_counter;
    uint32_t query_performance_frequency;
    uint32_t time_get_time;
    uint32_t time_begin_period;
    uint32_t time_end_period;
    uint32_t time_get_dev_caps;
    uint32_t time_set_event;
    uint32_t time_kill_event;
} StrongholdClockHleStubAddresses;

typedef struct {
    StrongholdX86CpuState *source_cpu;
    const StrongholdRecompDispatch *dispatch;
} StrongholdClockHleGuestDispatcher;

/* Concrete serial callback executor. It clones the current guest CPU state,
 * pushes the five WinMM arguments plus a synthetic return address, dispatches
 * the translated callback, then verifies stdcall stack restoration. */
bool stronghold_clock_hle_guest_dispatch_timer(
    void *user,
    uint32_t callback_va,
    const uint32_t args[5]);

typedef enum {
    STRONGHOLD_CLOCK_HLE_BIND_OK = 0,
    STRONGHOLD_CLOCK_HLE_BIND_INVALID,
    STRONGHOLD_CLOCK_HLE_BIND_FULL,
    STRONGHOLD_CLOCK_HLE_BIND_CONFLICT,
    STRONGHOLD_CLOCK_HLE_BIND_IMPORT_ERROR,
    STRONGHOLD_CLOCK_HLE_BIND_DISPATCH_ERROR
} StrongholdClockHleBindResult;

/* Bind the nine verified Kernel32/WinMM imports to caller-reserved guest stub
 * VAs and register their HLE handlers. No fixed addresses are assumed. The
 * operation validates capacity, duplicates and address collisions before
 * publishing any new entries. */
StrongholdClockHleBindResult stronghold_clock_hle_bind_imports(
    StrongholdWin32ImportTable *imports,
    StrongholdRecompDispatch *dispatch,
    const StrongholdClockHleStubAddresses *stub_addresses,
    size_t *failed_index);

/* Monotonic time is supplied by the platform host in microseconds. */
/* Default host adapter over the project's CLOCK_MONOTONIC microsecond source. */
bool stronghold_clock_hle_platform_monotonic_read(
    void *user, uint64_t *now_us);

void stronghold_clock_hle_get_tick_count(StrongholdX86CpuState *cpu);
void stronghold_clock_hle_query_performance_counter(StrongholdX86CpuState *cpu);
void stronghold_clock_hle_query_performance_frequency(StrongholdX86CpuState *cpu);
void stronghold_clock_hle_time_get_time(StrongholdX86CpuState *cpu);

/* WinMM time-period reference counts are bookkeeping. The platform host may
 * query the strictest active period and decide whether it can honor it. */
void stronghold_clock_hle_time_begin_period(StrongholdX86CpuState *cpu);
void stronghold_clock_hle_time_end_period(StrongholdX86CpuState *cpu);
void stronghold_clock_hle_time_get_dev_caps(StrongholdX86CpuState *cpu);
void stronghold_clock_hle_time_set_event(StrongholdX86CpuState *cpu);
void stronghold_clock_hle_time_kill_event(StrongholdX86CpuState *cpu);
uint32_t stronghold_clock_hle_requested_period_ms(
    const StrongholdWin32HleContext *context);

/* Run due periodic events from the host's main/scheduler thread. The callback
 * adapter must execute callback_va as guest x86 code with the supplied five
 * WinMM arguments; a guest VA is never cast to a host function pointer.
 * Missed periods are coalesced instead of generating catch-up callback bursts. */
bool stronghold_clock_hle_pump(
    StrongholdWin32HleContext *context,
    uint32_t *callbacks_dispatched);

#endif
