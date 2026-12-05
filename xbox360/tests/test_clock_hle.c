#include "clock_hle.h"

#include "guest_memory.h"
#include "recomp_cpu.h"
#include "recomp_call.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

enum {
    GUEST_BASE = 0x00400000u,
    ARENA_SIZE = 0x1000u,
    STACK_VA = GUEST_BASE + 0x100u,
    RETURN_VA = GUEST_BASE + 0x800u,
    CAPS_VA = GUEST_BASE + 0x300u,
    QPC_VA = GUEST_BASE + 0x320u,
    TIMER_CALLBACK_VA = 0x00467F70u
};

typedef struct {
    uint64_t now_us;
    uint32_t calls;
    uint32_t callback_va;
    uint32_t callback_args[5];
    bool clock_unavailable;
    bool callback_failure;
} FakeClock;

static bool fake_clock_read(void *user, uint64_t *now_us)
{
    FakeClock *const fake = (FakeClock *)user;
    if (fake->clock_unavailable)
        return false;
    *now_us = fake->now_us;
    return true;
}

static void test_guest_timer_callback(StrongholdX86CpuState *cpu)
{
    /* This is an ABI fixture bound at the source callback VA. It tests the
     * dispatcher stack contract; it is not a lift of the proprietary routine. */
    if (cpu == NULL || cpu->host_context == NULL || cpu->memory == NULL) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    StrongholdWin32HleContext *const context =
        (StrongholdWin32HleContext *)cpu->host_context;
    FakeClock *const fake = (FakeClock *)context->clock_user;
    if (fake == NULL) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }

    const uint32_t esp = cpu->gpr[STRONGHOLD_X86_ESP];
    for (uint32_t i = 0u; i < 5u; ++i) {
        const uint64_t address = (uint64_t)esp + 4u + (uint64_t)i * 4u;
        if (address > UINT32_MAX ||
            !stronghold_guest_read32(
                cpu->memory, (uint32_t)address, &fake->callback_args[i])) {
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
            return;
        }
    }

    ++fake->calls;
    fake->callback_va = TIMER_CALLBACK_VA;
    if (fake->callback_failure) {
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
        return;
    }
    if (!stronghold_x86_ret32(cpu, cpu->memory, 20u))
        cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
}

static void prepare_call(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    uint32_t argument_count,
    const uint32_t *arguments)
{
    cpu->gpr[STRONGHOLD_X86_ESP] = STACK_VA;
    cpu->exception_code = 0u;
    cpu->eip = 0u;
    assert(stronghold_guest_write32(memory, STACK_VA, RETURN_VA));
    for (uint32_t i = 0u; i < argument_count; ++i) {
        assert(stronghold_guest_write32(
            memory, STACK_VA + 4u + i * 4u, arguments[i]));
    }
}

int main(void)
{
    uint8_t arena[ARENA_SIZE] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context = { 0 };
    StrongholdX86CpuState cpu;
    FakeClock fake = { 0 };

    assert(stronghold_guest_memory_init(
        &memory, arena, GUEST_BASE, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    uint64_t platform_now_before = 0u;
    uint64_t platform_now_after = 0u;
    assert(stronghold_clock_hle_platform_monotonic_read(
        NULL, &platform_now_before));
    assert(stronghold_clock_hle_platform_monotonic_read(
        NULL, &platform_now_after));
    assert(platform_now_after >= platform_now_before);
    stronghold_x86_cpu_reset(&cpu);
    cpu.host_context = &context;

    /* Import registration populates both the PE import resolver and guest
     * EIP dispatcher; stub VAs are supplied by the caller, never guessed. */
    StrongholdWin32ImportBinding import_storage[9];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[10];
    StrongholdRecompDispatch dispatch;
    const StrongholdClockHleStubAddresses stub_addresses = {
        .get_tick_count = 0x00600000u,
        .query_performance_counter = 0x00600004u,
        .query_performance_frequency = 0x00600008u,
        .time_get_time = 0x0060000Cu,
        .time_begin_period = 0x00600010u,
        .time_end_period = 0x00600014u,
        .time_get_dev_caps = 0x00600018u,
        .time_set_event = 0x0060001Cu,
        .time_kill_event = 0x00600020u
    };
    size_t failed_index = SIZE_MAX;
    assert(stronghold_win32_import_table_init(
        &imports, import_storage, 9u));
    assert(stronghold_recomp_dispatch_init(
        &dispatch, dispatch_storage, 10u));
    assert(stronghold_clock_hle_bind_imports(
        &imports, &dispatch, &stub_addresses, &failed_index) ==
        STRONGHOLD_CLOCK_HLE_BIND_OK);
    assert(imports.count == 9u && dispatch.count == 9u);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    assert(stronghold_recomp_bind(
        &dispatch, TIMER_CALLBACK_VA, test_guest_timer_callback) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    StrongholdClockHleGuestDispatcher timer_executor = {
        &cpu, &dispatch
    };
    stronghold_win32_hle_set_clock(
        &context, fake_clock_read, &fake,
        stronghold_clock_hle_guest_dispatch_timer, &timer_executor);

    StrongholdPe32Import import_probe = { 0 };
    (void)strcpy(import_probe.module, "kernel32.DLL");
    (void)strcpy(import_probe.name, "GetTickCount");
    uint32_t resolved_stub = 0u;
    assert(stronghold_win32_import_resolve(
        &imports, &import_probe, &resolved_stub));
    assert(resolved_stub == stub_addresses.get_tick_count);

    /* A duplicate guest VA is rejected before either table is modified. */
    StrongholdWin32ImportBinding bad_import_storage[9];
    StrongholdWin32ImportTable bad_imports;
    StrongholdRecompEntry bad_dispatch_storage[9];
    StrongholdRecompDispatch bad_dispatch;
    StrongholdClockHleStubAddresses bad_stub_addresses = stub_addresses;
    bad_stub_addresses.time_get_time = bad_stub_addresses.time_begin_period;
    assert(stronghold_win32_import_table_init(
        &bad_imports, bad_import_storage, 9u));
    assert(stronghold_recomp_dispatch_init(
        &bad_dispatch, bad_dispatch_storage, 9u));
    assert(stronghold_clock_hle_bind_imports(
        &bad_imports, &bad_dispatch, &bad_stub_addresses, &failed_index) ==
        STRONGHOLD_CLOCK_HLE_BIND_CONFLICT);
    assert(failed_index == 4u);
    assert(bad_imports.count == 0u && bad_dispatch.count == 0u);

    /* The imported thunk dispatches back into the HLE with the real CPU state. */
    fake.now_us = 77654321u;
    prepare_call(&cpu, &memory, 0u, NULL);
    cpu.eip = stub_addresses.get_tick_count;
    assert(stronghold_recomp_step(&dispatch, &cpu) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 77654u);
    assert(cpu.eip == RETURN_VA);

    /* GetTickCount/timeGetTime use the same monotonic microsecond source. */
    fake.now_us = 12345678u;
    prepare_call(&cpu, &memory, 0u, NULL);
    stronghold_clock_hle_get_tick_count(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 12345u);
    assert(cpu.eip == RETURN_VA);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == STACK_VA + 4u);

    /* DWORD milliseconds wrap exactly at 2^32. */
    fake.now_us = UINT64_C(0x100000000) * 1000u + 4321u;
    prepare_call(&cpu, &memory, 0u, NULL);
    stronghold_clock_hle_time_get_time(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 4u);

    /* QPC is microseconds; QPF is one million ticks per second. */
    fake.now_us = 9876543u;
    const uint32_t qpc_args[] = { QPC_VA };
    prepare_call(&cpu, &memory, 1u, qpc_args);
    stronghold_clock_hle_query_performance_counter(&cpu);
    uint64_t qpc = 0u;
    assert(stronghold_guest_read64(&memory, QPC_VA, &qpc));
    assert(qpc == 9876543u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == STACK_VA + 8u);

    prepare_call(&cpu, &memory, 1u, qpc_args);
    stronghold_clock_hle_query_performance_frequency(&cpu);
    assert(stronghold_guest_read64(&memory, QPC_VA, &qpc));
    assert(qpc == 1000000u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);

    /* The source image asks for TIMECAPS and clamps its chosen period. */
    const uint32_t caps_args[] = { CAPS_VA, 8u };
    prepare_call(&cpu, &memory, 2u, caps_args);
    stronghold_clock_hle_time_get_dev_caps(&cpu);
    uint32_t minimum_ms = 0u, maximum_ms = 0u;
    assert(stronghold_guest_read32(&memory, CAPS_VA, &minimum_ms));
    assert(stronghold_guest_read32(&memory, CAPS_VA + 4u, &maximum_ms));
    assert(minimum_ms == 1u && maximum_ms == 1000u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == STACK_VA + 12u);

    const uint32_t short_caps[] = { CAPS_VA, 4u };
    prepare_call(&cpu, &memory, 2u, short_caps);
    stronghold_clock_hle_time_get_dev_caps(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 129u);

    /* Period requests are reference-counted, not claimed as hardware changes. */
    const uint32_t period_args[] = { 10u };
    prepare_call(&cpu, &memory, 1u, period_args);
    stronghold_clock_hle_time_begin_period(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(context.period_refcounts[10] == 1u);
    assert(stronghold_clock_hle_requested_period_ms(&context) == 10u);

    prepare_call(&cpu, &memory, 1u, period_args);
    stronghold_clock_hle_time_begin_period(&cpu);
    assert(context.period_refcounts[10] == 2u);
    prepare_call(&cpu, &memory, 1u, period_args);
    stronghold_clock_hle_time_end_period(&cpu);
    assert(context.period_refcounts[10] == 1u);
    prepare_call(&cpu, &memory, 1u, period_args);
    stronghold_clock_hle_time_end_period(&cpu);
    assert(context.period_refcounts[10] == 0u);
    assert(stronghold_clock_hle_requested_period_ms(&context) == 0u);
    prepare_call(&cpu, &memory, 1u, period_args);
    stronghold_clock_hle_time_end_period(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 97u);

    /* Exact callback VA recovered from the pinned Stronghold HD executable. */
    const uint32_t timer_args[] = {
        50u, 10u, TIMER_CALLBACK_VA, 0xDEADBEEFu, 1u
    };
    prepare_call(&cpu, &memory, 5u, timer_args);
    fake.now_us = 200000u;
    fake.calls = 0u;
    stronghold_clock_hle_time_set_event(&cpu);
    const uint32_t timer_id = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(timer_id == 1u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == STACK_VA + 24u);

    uint32_t callbacks = 99u;
    assert(stronghold_clock_hle_pump(&context, &callbacks));
    assert(callbacks == 0u && fake.calls == 0u);

    fake.now_us = 250000u;
    assert(stronghold_clock_hle_pump(&context, &callbacks));
    assert(callbacks == 1u && fake.calls == 1u);
    assert(fake.callback_va == TIMER_CALLBACK_VA);
    assert(fake.callback_args[0] == timer_id);
    assert(fake.callback_args[1] == 0u);
    assert(fake.callback_args[2] == 0xDEADBEEFu);
    assert(fake.callback_args[3] == 0u && fake.callback_args[4] == 0u);

    /* Missed periods coalesce rather than causing a catch-up burst. */
    fake.now_us = 400000u;
    assert(stronghold_clock_hle_pump(&context, &callbacks));
    assert(callbacks == 1u && fake.calls == 2u);

    const uint32_t kill_args[] = { timer_id };
    prepare_call(&cpu, &memory, 1u, kill_args);
    stronghold_clock_hle_time_kill_event(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(!context.timers[0].active);
    fake.now_us = 450000u;
    assert(stronghold_clock_hle_pump(&context, &callbacks));
    assert(callbacks == 0u);

    /* Unsupported timer modes fail closed. */
    const uint32_t bad_flags[] = {
        50u, 10u, TIMER_CALLBACK_VA, 0u, 0u
    };
    prepare_call(&cpu, &memory, 5u, bad_flags);
    stronghold_clock_hle_time_set_event(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);

    /* A failed host callback executor deactivates the event. */
    prepare_call(&cpu, &memory, 5u, timer_args);
    fake.now_us = 500000u;
    fake.callback_failure = true;
    stronghold_clock_hle_time_set_event(&cpu);
    const uint32_t failed_timer_id = cpu.gpr[STRONGHOLD_X86_EAX];
    assert(failed_timer_id != 0u);
    fake.now_us = 550000u;
    assert(!stronghold_clock_hle_pump(&context, &callbacks));
    assert(!context.timers[0].active);

    /* Missing clock reports a distinct failure rather than a fake timestamp. */
    fake.clock_unavailable = true;
    prepare_call(&cpu, &memory, 0u, NULL);
    stronghold_clock_hle_time_get_time(&cpu);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == STACK_VA);
    puts("clock_hle: PASS");
    return 0;
}
