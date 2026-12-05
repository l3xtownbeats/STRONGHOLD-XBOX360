#include "clock_hle.h"

#include "recomp_call.h"
#include "monotonic_clock.h"

#include <stddef.h>
#include <string.h>

enum {
    STRONGHOLD_WINMM_TIMERR_NOERROR = 0u,
    STRONGHOLD_WINMM_TIMERR_NOCANDO = 97u,
    STRONGHOLD_WINMM_TIMERR_STRUCT = 129u,
    STRONGHOLD_WINMM_TIME_PERIODIC = 1u,
    STRONGHOLD_WINMM_CAPS_MIN_MS = 1u,
    STRONGHOLD_WINMM_CAPS_MAX_MS = 1000u
};

#define STRONGHOLD_QPC_FREQUENCY UINT64_C(1000000)

bool stronghold_clock_hle_platform_monotonic_read(
    void *user,
    uint64_t *now_us)
{
    (void)user;
    return stronghold_monotonic_time_us(now_us);
}

typedef struct {
    uint32_t period_min_ms;
    uint32_t period_max_ms;
} StrongholdWinmmTimeCaps;

static StrongholdWin32HleContext *get_context(StrongholdX86CpuState *cpu)
{
    return cpu != NULL
        ? (StrongholdWin32HleContext *)cpu->host_context
        : NULL;
}

static void raise_access_violation(StrongholdX86CpuState *cpu)
{
    if (cpu != NULL)
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
}

static void raise_clock_unavailable(StrongholdX86CpuState *cpu)
{
    if (cpu != NULL)
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE;
}

static bool read_stdcall_args(
    StrongholdX86CpuState *cpu,
    StrongholdWin32HleContext *context,
    uint32_t count,
    uint32_t *args)
{
    if (cpu == NULL || context == NULL || context->memory == NULL ||
        (count != 0u && args == NULL))
        return false;

    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    for (uint32_t i = 0u; i < count; ++i) {
        const uint64_t address = (uint64_t)esp + 4u + (uint64_t)i * 4u;
        if (address > UINT32_MAX ||
            !stronghold_guest_read32(
                context->memory, (uint32_t)address, &args[i]))
            return false;
    }
    return true;
}

static bool finish_stdcall(
    StrongholdX86CpuState *cpu,
    StrongholdWin32HleContext *context,
    uint16_t argument_bytes)
{
    if (cpu == NULL || context == NULL || context->memory == NULL ||
        !stronghold_x86_ret32(cpu, context->memory, argument_bytes)) {
        raise_access_violation(cpu);
        return false;
    }
    return true;
}

static bool read_clock(
    StrongholdWin32HleContext *context,
    uint64_t *now_us)
{
    return context != NULL && now_us != NULL &&
        context->clock_read != NULL &&
        context->clock_read(context->clock_user, now_us);
}

static bool timer_id_active(
    const StrongholdWin32HleContext *context,
    uint32_t id)
{
    for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i) {
        if (context->timers[i].active && context->timers[i].id == id)
            return true;
    }
    return false;
}

static uint32_t allocate_timer_id(StrongholdWin32HleContext *context)
{
    uint32_t candidate = context->next_timer_id;
    if (candidate == 0u)
        candidate = 1u;

    /* At most eight timers may be live, so nine probes always find a free ID
     * unless the state is corrupt. ID zero is reserved for failure. */
    for (uint32_t tries = 0u;
         tries <= STRONGHOLD_WINMM_MAX_TIMERS;
         ++tries) {
        if (candidate != 0u && !timer_id_active(context, candidate)) {
            context->next_timer_id = candidate + 1u;
            if (context->next_timer_id == 0u)
                context->next_timer_id = 1u;
            return candidate;
        }
        ++candidate;
        if (candidate == 0u)
            candidate = 1u;
    }
    return 0u;
}

static void hle_clock_milliseconds(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint64_t now_us = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL || context->memory == NULL) {
        raise_access_violation(cpu);
        return;
    }
    if (!read_clock(context, &now_us)) {
        raise_clock_unavailable(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 0u))
        return;

    /* Windows GetTickCount/timeGetTime return DWORD milliseconds and wrap. */
    cpu->gpr[STRONGHOLD_X86_EAX] = (uint32_t)(now_us / 1000u);
}

void stronghold_clock_hle_get_tick_count(StrongholdX86CpuState *cpu)
{
    hle_clock_milliseconds(cpu);
}

void stronghold_clock_hle_time_get_time(StrongholdX86CpuState *cpu)
{
    hle_clock_milliseconds(cpu);
}

void stronghold_clock_hle_query_performance_counter(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];
    uint64_t now_us = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_access_violation(cpu);
        return;
    }
    if (!read_clock(context, &now_us)) {
        raise_clock_unavailable(cpu);
        return;
    }
    if (!stronghold_guest_write64(context->memory, args[0], now_us)) {
        raise_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

void stronghold_clock_hle_query_performance_frequency(
    StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_access_violation(cpu);
        return;
    }
    if (!stronghold_guest_write64(
            context->memory, args[0], STRONGHOLD_QPC_FREQUENCY)) {
        raise_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = 1u;
}

static void hle_time_period(
    StrongholdX86CpuState *cpu,
    bool begin)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    uint32_t result = STRONGHOLD_WINMM_TIMERR_NOCANDO;
    const uint32_t period_ms = args[0];
    if (period_ms > 0u &&
        period_ms <= STRONGHOLD_WINMM_MAX_PERIOD_MS) {
        uint16_t *const refs = &context->period_refcounts[period_ms];
        if (begin) {
            if (*refs < UINT16_MAX) {
                ++*refs;
                result = STRONGHOLD_WINMM_TIMERR_NOERROR;
            }
        } else if (*refs > 0u) {
            --*refs;
            result = STRONGHOLD_WINMM_TIMERR_NOERROR;
        }
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_clock_hle_time_begin_period(StrongholdX86CpuState *cpu)
{
    hle_time_period(cpu, true);
}

void stronghold_clock_hle_time_end_period(StrongholdX86CpuState *cpu)
{
    hle_time_period(cpu, false);
}

void stronghold_clock_hle_time_get_dev_caps(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[2];

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 2u, args)) {
        raise_access_violation(cpu);
        return;
    }

    uint32_t result = STRONGHOLD_WINMM_TIMERR_STRUCT;
    if (args[1] >= sizeof(StrongholdWinmmTimeCaps) &&
        args[0] <= UINT32_MAX - 4u) {
        uint32_t previous_min = 0u;
        uint32_t previous_max = 0u;
        const bool output_range_valid =
            stronghold_guest_read32(
                context->memory, args[0], &previous_min) &&
            stronghold_guest_read32(
                context->memory, args[0] + 4u, &previous_max);
        if (output_range_valid) {
            const StrongholdWinmmTimeCaps caps = {
                STRONGHOLD_WINMM_CAPS_MIN_MS,
                STRONGHOLD_WINMM_CAPS_MAX_MS
            };
            const bool write_min = stronghold_guest_write32(
                context->memory, args[0], caps.period_min_ms);
            const bool write_max = write_min && stronghold_guest_write32(
                context->memory, args[0] + 4u, caps.period_max_ms);
            if (write_max)
                result = STRONGHOLD_WINMM_TIMERR_NOERROR;
        }
    }

    if (!finish_stdcall(cpu, context, 8u))
        return;
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

void stronghold_clock_hle_time_set_event(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[5];
    uint64_t now_us = 0u;

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 5u, args)) {
        raise_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 20u))
        return;

    /* The verified HD call requests a 50 ms periodic function callback.
     * Reject unsupported modes and an unbound x86 callback executor instead
     * of reporting a timer that cannot actually call into the guest image. */
    if (args[0] == 0u || args[0] > 60000u ||
        args[2] == 0u ||
        args[4] != STRONGHOLD_WINMM_TIME_PERIODIC ||
        args[1] > STRONGHOLD_WINMM_MAX_PERIOD_MS ||
        context->invoke_guest_timer == NULL ||
        !read_clock(context, &now_us) ||
        now_us > UINT64_MAX - (uint64_t)args[0] * 1000u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    size_t slot = STRONGHOLD_WINMM_MAX_TIMERS;
    for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i) {
        if (!context->timers[i].active) {
            slot = i;
            break;
        }
    }
    if (slot == STRONGHOLD_WINMM_MAX_TIMERS) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }

    const uint32_t id = allocate_timer_id(context);
    if (id == 0u) {
        cpu->gpr[STRONGHOLD_X86_EAX] = 0u;
        return;
    }
    context->timers[slot] = (StrongholdWin32HleTimer){
        .id = id,
        .callback_va = args[2],
        .user = args[3],
        .delay_ms = args[0],
        .resolution_ms = args[1],
        .event_flags = args[4],
        .next_due_us = now_us + (uint64_t)args[0] * 1000u,
        .active = true
    };
    cpu->gpr[STRONGHOLD_X86_EAX] = id;
}

void stronghold_clock_hle_time_kill_event(StrongholdX86CpuState *cpu)
{
    StrongholdWin32HleContext *const context = get_context(cpu);
    uint32_t args[1];

    if (cpu == NULL)
        return;
    if (context == NULL ||
        !read_stdcall_args(cpu, context, 1u, args)) {
        raise_access_violation(cpu);
        return;
    }
    if (!finish_stdcall(cpu, context, 4u))
        return;

    uint32_t result = STRONGHOLD_WINMM_TIMERR_NOCANDO;
    for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i) {
        StrongholdWin32HleTimer *const timer = &context->timers[i];
        if (timer->active && timer->id == args[0]) {
            timer->active = false;
            result = STRONGHOLD_WINMM_TIMERR_NOERROR;
            break;
        }
    }
    cpu->gpr[STRONGHOLD_X86_EAX] = result;
}

uint32_t stronghold_clock_hle_requested_period_ms(
    const StrongholdWin32HleContext *context)
{
    if (context == NULL)
        return 0u;

    for (uint32_t period_ms = 1u;
         period_ms <= STRONGHOLD_WINMM_MAX_PERIOD_MS;
         ++period_ms) {
        if (context->period_refcounts[period_ms] != 0u)
            return period_ms;
    }
    return 0u;
}

bool stronghold_clock_hle_pump(
    StrongholdWin32HleContext *context,
    uint32_t *callbacks_dispatched)
{
    if (callbacks_dispatched != NULL)
        *callbacks_dispatched = 0u;
    if (context == NULL || context->memory == NULL)
        return false;

    bool any_active = false;
    for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i)
        any_active = any_active || context->timers[i].active;
    if (!any_active)
        return true;

    uint64_t now_us = 0u;
    if (!read_clock(context, &now_us) ||
        context->invoke_guest_timer == NULL)
        return false;

    uint32_t dispatched = 0u;
    for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i) {
        StrongholdWin32HleTimer *const timer = &context->timers[i];
        if (!timer->active || now_us < timer->next_due_us)
            continue;

        const StrongholdWin32HleTimer snapshot = *timer;
        const uint64_t interval_us = (uint64_t)snapshot.delay_ms * 1000u;
        if (interval_us == 0u || now_us > UINT64_MAX - interval_us)
            return false;

        /* Update before invoking: a callback may kill its own timer. Delayed
         * frames coalesce, preventing an unbounded catch-up burst. */
        timer->next_due_us = now_us + interval_us;
        const uint32_t callback_args[5] = {
            snapshot.id, 0u, snapshot.user, 0u, 0u
        };
        if (!context->invoke_guest_timer(
                context->timer_user, snapshot.callback_va, callback_args)) {
            if (timer->active && timer->id == snapshot.id)
                timer->active = false;
            return false;
        }
        ++dispatched;
    }

    if (callbacks_dispatched != NULL)
        *callbacks_dispatched = dispatched;
    return true;
}


typedef struct {
    const char *module;
    const char *name;
    uint32_t guest_stub_va;
    StrongholdRecompFunction function;
} StrongholdClockImportSpec;

StrongholdClockHleBindResult stronghold_clock_hle_bind_imports(
    StrongholdWin32ImportTable *imports,
    StrongholdRecompDispatch *dispatch,
    const StrongholdClockHleStubAddresses *stub_addresses,
    size_t *failed_index)
{
    if (failed_index != NULL)
        *failed_index = SIZE_MAX;
    if (imports == NULL || dispatch == NULL || stub_addresses == NULL ||
        imports->count > imports->capacity ||
        dispatch->count > dispatch->capacity ||
        (imports->capacity != 0u && imports->bindings == NULL) ||
        (dispatch->capacity != 0u && dispatch->entries == NULL))
        return STRONGHOLD_CLOCK_HLE_BIND_INVALID;

    const StrongholdClockImportSpec specs[] = {
        { "KERNEL32.dll", "GetTickCount",
          stub_addresses->get_tick_count,
          stronghold_clock_hle_get_tick_count },
        { "KERNEL32.dll", "QueryPerformanceCounter",
          stub_addresses->query_performance_counter,
          stronghold_clock_hle_query_performance_counter },
        { "KERNEL32.dll", "QueryPerformanceFrequency",
          stub_addresses->query_performance_frequency,
          stronghold_clock_hle_query_performance_frequency },
        { "WINMM.dll", "timeGetTime",
          stub_addresses->time_get_time,
          stronghold_clock_hle_time_get_time },
        { "WINMM.dll", "timeBeginPeriod",
          stub_addresses->time_begin_period,
          stronghold_clock_hle_time_begin_period },
        { "WINMM.dll", "timeEndPeriod",
          stub_addresses->time_end_period,
          stronghold_clock_hle_time_end_period },
        { "WINMM.dll", "timeGetDevCaps",
          stub_addresses->time_get_dev_caps,
          stronghold_clock_hle_time_get_dev_caps },
        { "WINMM.dll", "timeSetEvent",
          stub_addresses->time_set_event,
          stronghold_clock_hle_time_set_event },
        { "WINMM.dll", "timeKillEvent",
          stub_addresses->time_kill_event,
          stronghold_clock_hle_time_kill_event }
    };
    const size_t count = sizeof(specs) / sizeof(specs[0]);

    if (imports->capacity - imports->count < count ||
        dispatch->capacity - dispatch->count < count)
        return STRONGHOLD_CLOCK_HLE_BIND_FULL;

    /* Validate every proposed guest VA and both destination tables before
     * writing either one. This catches collisions with unrelated HLE stubs. */
    for (size_t i = 0u; i < count; ++i) {
        if (specs[i].guest_stub_va == 0u ||
            specs[i].function == NULL) {
            if (failed_index != NULL)
                *failed_index = i;
            return STRONGHOLD_CLOCK_HLE_BIND_INVALID;
        }
        for (size_t j = 0u; j < i; ++j) {
            if (specs[j].guest_stub_va == specs[i].guest_stub_va) {
                if (failed_index != NULL)
                    *failed_index = i;
                return STRONGHOLD_CLOCK_HLE_BIND_CONFLICT;
            }
        }
        for (size_t j = 0u; j < dispatch->count; ++j) {
            if (dispatch->entries[j].guest_va == specs[i].guest_stub_va) {
                if (failed_index != NULL)
                    *failed_index = i;
                return STRONGHOLD_CLOCK_HLE_BIND_CONFLICT;
            }
        }

        StrongholdPe32Import probe = { 0 };
        const size_t module_length = strlen(specs[i].module);
        const size_t name_length = strlen(specs[i].name);
        if (module_length >= sizeof(probe.module) ||
            name_length >= sizeof(probe.name)) {
            if (failed_index != NULL)
                *failed_index = i;
            return STRONGHOLD_CLOCK_HLE_BIND_INVALID;
        }
        memcpy(probe.module, specs[i].module, module_length + 1u);
        memcpy(probe.name, specs[i].name, name_length + 1u);
        uint32_t existing_stub = 0u;
        if (stronghold_win32_import_resolve(
                imports, &probe, &existing_stub)) {
            if (failed_index != NULL)
                *failed_index = i;
            return STRONGHOLD_CLOCK_HLE_BIND_CONFLICT;
        }
    }

    const size_t old_import_count = imports->count;
    const size_t old_dispatch_count = dispatch->count;
    for (size_t i = 0u; i < count; ++i) {
        const StrongholdWin32ImportResult import_result =
            stronghold_win32_import_bind_name(
                imports, specs[i].module, specs[i].name,
                specs[i].guest_stub_va);
        if (import_result != STRONGHOLD_WIN32_IMPORT_OK) {
            imports->count = old_import_count;
            dispatch->count = old_dispatch_count;
            if (failed_index != NULL)
                *failed_index = i;
            return import_result == STRONGHOLD_WIN32_IMPORT_FULL
                ? STRONGHOLD_CLOCK_HLE_BIND_FULL
                : STRONGHOLD_CLOCK_HLE_BIND_IMPORT_ERROR;
        }

        const StrongholdRecompDispatchResult dispatch_result =
            stronghold_recomp_bind(
                dispatch, specs[i].guest_stub_va, specs[i].function);
        if (dispatch_result != STRONGHOLD_RECOMP_DISPATCH_OK) {
            imports->count = old_import_count;
            dispatch->count = old_dispatch_count;
            if (failed_index != NULL)
                *failed_index = i;
            return dispatch_result == STRONGHOLD_RECOMP_DISPATCH_FULL
                ? STRONGHOLD_CLOCK_HLE_BIND_FULL
                : STRONGHOLD_CLOCK_HLE_BIND_DISPATCH_ERROR;
        }
    }
    return STRONGHOLD_CLOCK_HLE_BIND_OK;
}


bool stronghold_clock_hle_guest_dispatch_timer(
    void *user,
    uint32_t callback_va,
    const uint32_t args[5])
{
    const StrongholdClockHleGuestDispatcher *const executor =
        (const StrongholdClockHleGuestDispatcher *)user;
    if (executor == NULL || executor->source_cpu == NULL ||
        executor->dispatch == NULL || callback_va == 0u || args == NULL)
        return false;

    const StrongholdX86CpuState *const source = executor->source_cpu;
    if (source->memory == NULL || source->exception_code != 0u ||
        source->dispatch_depth >= 1024u)
        return false;

    /* WinMM invokes a CALLBACK/STDCall procedure with five DWORD-sized
     * parameters. Execute it on a private CPU snapshot, but share guest
     * memory and HLE context so callback memory effects are retained while
     * asynchronous register changes do not corrupt the suspended game frame. */
    StrongholdX86CpuState callback_cpu = *source;
    StrongholdGuestMemory *const memory = source->memory;
    const uint32_t original_esp =
        source->gpr[STRONGHOLD_X86_ESP];
    const uint32_t synthetic_return_va = UINT32_MAX;

    callback_cpu.dispatch = executor->dispatch;
    callback_cpu.exception_code = 0u;

    /* x86 pushes arguments right-to-left, then CALL pushes the return VA. */
    for (size_t i = 5u; i > 0u; --i) {
        if (!stronghold_x86_push32(
                &callback_cpu, memory, args[i - 1u]))
            return false;
    }
    if (!stronghold_x86_push32(
            &callback_cpu, memory, synthetic_return_va))
        return false;

    callback_cpu.eip = callback_va;
    const StrongholdRecompDispatchResult result =
        stronghold_recomp_invoke(
            executor->dispatch, callback_va, &callback_cpu);

    /* A callback that has no recovered dispatcher entry, faults, returns
     * through the wrong convention, or corrupts ESP is rejected. */
    return result == STRONGHOLD_RECOMP_DISPATCH_OK &&
        callback_cpu.exception_code == 0u &&
        callback_cpu.eip == synthetic_return_va &&
        callback_cpu.gpr[STRONGHOLD_X86_ESP] == original_esp;
}
