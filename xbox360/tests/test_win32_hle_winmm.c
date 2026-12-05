#include "win32_hle.h"

#include "guest_memory.h"
#include "recomp_cpu.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

enum {
    TEST_BASE = 0x00001000u,
    TEST_BYTES = 0x00002000u,
    TEST_STACK = 0x00001100u,
    TEST_CAPS = 0x00001800u,
    TEST_RETURN = 0x00401234u,
    TEST_TIMER_CALLBACK = 0x00405678u
};

typedef struct {
    uint64_t now_us;
    bool clock_ok;
    bool callback_ok;
    size_t callback_count;
    uint32_t callback_va;
    uint32_t args[5];
} FakeWinmm;

static bool fake_clock_read(void *user, uint64_t *now_us)
{
    FakeWinmm *const fake = (FakeWinmm *)user;
    if (fake == NULL || now_us == NULL || !fake->clock_ok)
        return false;
    *now_us = fake->now_us;
    return true;
}

static bool fake_invoke_guest_timer(
    void *user, uint32_t callback_va, const uint32_t args[5])
{
    FakeWinmm *const fake = (FakeWinmm *)user;
    if (fake == NULL || args == NULL || !fake->callback_ok)
        return false;
    ++fake->callback_count;
    fake->callback_va = callback_va;
    memcpy(fake->args, args, sizeof(fake->args));
    return true;
}

static void prepare_call(StrongholdX86CpuState *cpu,
                         StrongholdGuestMemory *memory,
                         StrongholdWin32HleContext *context,
                         uint32_t argument_count,
                         const uint32_t *arguments)
{
    assert(cpu != NULL && memory != NULL && context != NULL);
    assert(stronghold_guest_write32(memory, TEST_STACK, TEST_RETURN));
    for (uint32_t i = 0u; i < argument_count; ++i)
        assert(stronghold_guest_write32(
            memory, TEST_STACK + 4u + i * 4u, arguments[i]));
    cpu->memory = memory;
    cpu->host_context = context;
    cpu->esp = TEST_STACK;
    cpu->eip = UINT32_C(0xF0000100);
    cpu->exception_code = 0u;
}

static void assert_returned(const StrongholdX86CpuState *cpu,
                            uint32_t argument_count)
{
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == TEST_RETURN);
    assert(cpu->esp == TEST_STACK + 4u + argument_count * 4u);
}

int main(void)
{
    uint8_t arena[TEST_BYTES] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    FakeWinmm fake = {
        .now_us = UINT64_C(5123456),
        .clock_ok = true,
        .callback_ok = true
    };
    uint32_t args[5] = { 0 };
    uint32_t min_period = 0u, max_period = 0u, timer_id = 0u;
    size_t callbacks = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    stronghold_x86_cpu_reset(&cpu);
    stronghold_win32_hle_set_clock(
        &context, fake_clock_read, &fake,
        fake_invoke_guest_timer, &fake);

    /* timeGetTime returns the low 32 bits of monotonic milliseconds. */
    prepare_call(&cpu, &memory, &context, 0u, NULL);
    stronghold_win32_hle_time_get_time(&cpu);
    assert_returned(&cpu, 0u);
    assert(cpu.eax == 5123u);

    /* TIMECAPS is an 8-byte {min,max} structure, written with bounded guest
       memory access. Too-small size returns MMSYSERR_INVALPARAM. */
    args[0] = TEST_CAPS;
    args[1] = 8u;
    prepare_call(&cpu, &memory, &context, 2u, args);
    stronghold_win32_hle_time_get_dev_caps(&cpu);
    assert_returned(&cpu, 2u);
    assert(cpu.eax == 0u);
    assert(stronghold_guest_read32(&memory, TEST_CAPS, &min_period));
    assert(stronghold_guest_read32(&memory, TEST_CAPS + 4u, &max_period));
    assert(min_period == 1u);
    assert(max_period == STRONGHOLD_WINMM_MAX_PERIOD_MS);

    args[1] = 4u;
    prepare_call(&cpu, &memory, &context, 2u, args);
    stronghold_win32_hle_time_get_dev_caps(&cpu);
    assert_returned(&cpu, 2u);
    assert(cpu.eax == 11u);

    /* timeBeginPeriod/timeEndPeriod maintain balanced per-period references. */
    args[0] = 2u;
    prepare_call(&cpu, &memory, &context, 1u, args);
    stronghold_win32_hle_time_begin_period(&cpu);
    assert_returned(&cpu, 1u);
    assert(cpu.eax == 0u && context.period_refcounts[2] == 1u);
    prepare_call(&cpu, &memory, &context, 1u, args);
    stronghold_win32_hle_time_begin_period(&cpu);
    assert_returned(&cpu, 1u);
    assert(cpu.eax == 0u && context.period_refcounts[2] == 2u);
    prepare_call(&cpu, &memory, &context, 1u, args);
    stronghold_win32_hle_time_end_period(&cpu);
    assert_returned(&cpu, 1u);
    assert(cpu.eax == 0u && context.period_refcounts[2] == 1u);
    prepare_call(&cpu, &memory, &context, 1u, args);
    stronghold_win32_hle_time_end_period(&cpu);
    assert_returned(&cpu, 1u);
    assert(cpu.eax == 0u && context.period_refcounts[2] == 0u);
    prepare_call(&cpu, &memory, &context, 1u, args);
    stronghold_win32_hle_time_end_period(&cpu);
    assert_returned(&cpu, 1u);
    assert(cpu.eax == 97u);
    args[0] = 0u;
    prepare_call(&cpu, &memory, &context, 1u, args);
    stronghold_win32_hle_time_begin_period(&cpu);
    assert_returned(&cpu, 1u);
    assert(cpu.eax == 97u);

    /* A periodic function timer is not invoked before it is due. Missed ticks
       are coalesced to one callback while preserving the original cadence. */
    fake.now_us = 0u;
    args[0] = 10u;                 /* delay ms */
    args[1] = 1u;                  /* resolution ms */
    args[2] = TEST_TIMER_CALLBACK; /* guest callback VA */
    args[3] = 0xAABBCCDDu;         /* user data */
    args[4] = 1u;                  /* TIME_PERIODIC, function callback */
    prepare_call(&cpu, &memory, &context, 5u, args);
    stronghold_win32_hle_time_set_event(&cpu);
    assert_returned(&cpu, 5u);
    timer_id = cpu.eax;
    assert(timer_id != 0u);
    assert(context.timers[0].active);
    assert(context.timers[0].next_due_us == 10000u);

    assert(stronghold_win32_hle_pump_timers(&context, &callbacks));
    assert(callbacks == 0u && fake.callback_count == 0u);
    fake.now_us = 35000u;
    assert(stronghold_win32_hle_pump_timers(&context, &callbacks));
    assert(callbacks == 1u && fake.callback_count == 1u);
    assert(fake.callback_va == TEST_TIMER_CALLBACK);
    assert(fake.args[0] == timer_id && fake.args[1] == 0u);
    assert(fake.args[2] == 0xAABBCCDDu);
    assert(context.timers[0].next_due_us == 40000u);
    assert(stronghold_win32_hle_pump_timers(&context, &callbacks));
    assert(callbacks == 0u && fake.callback_count == 1u);

    /* Unknown IDs fail with TIMERR_NOCANDO; the live periodic ID can be
       cancelled and is never called again. */
    args[0] = timer_id + 100u;
    prepare_call(&cpu, &memory, &context, 1u, args);
    stronghold_win32_hle_time_kill_event(&cpu);
    assert_returned(&cpu, 1u);
    assert(cpu.eax == 97u);
    args[0] = timer_id;
    prepare_call(&cpu, &memory, &context, 1u, args);
    stronghold_win32_hle_time_kill_event(&cpu);
    assert_returned(&cpu, 1u);
    assert(cpu.eax == 0u && !context.timers[0].active);
    fake.now_us = 100000u;
    assert(stronghold_win32_hle_pump_timers(&context, &callbacks));
    assert(callbacks == 0u && fake.callback_count == 1u);

    /* One-shot callbacks deactivate before invoking the guest callback. */
    fake.now_us = 200000u;
    args[0] = 5u;
    args[1] = 1u;
    args[2] = TEST_TIMER_CALLBACK;
    args[3] = 0x12345678u;
    args[4] = 0u;
    prepare_call(&cpu, &memory, &context, 5u, args);
    stronghold_win32_hle_time_set_event(&cpu);
    assert_returned(&cpu, 5u);
    timer_id = cpu.eax;
    assert(timer_id != 0u);
    fake.now_us = 205000u;
    assert(stronghold_win32_hle_pump_timers(&context, &callbacks));
    assert(callbacks == 1u && fake.callback_count == 2u);
    {
        bool one_shot_still_active = false;
        for (size_t i = 0u; i < STRONGHOLD_WINMM_MAX_TIMERS; ++i) {
            if (context.timers[i].id == timer_id)
                one_shot_still_active = context.timers[i].active;
        }
        assert(!one_shot_still_active);
    }

    /* Unknown callback modes are rejected; an absent clock fails closed. */
    args[4] = 0x10u;
    prepare_call(&cpu, &memory, &context, 5u, args);
    stronghold_win32_hle_time_set_event(&cpu);
    assert_returned(&cpu, 5u);
    assert(cpu.eax == 0u);
    fake.clock_ok = false;
    prepare_call(&cpu, &memory, &context, 0u, NULL);
    stronghold_win32_hle_time_get_time(&cpu);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_CLOCK_UNAVAILABLE);
    assert(cpu.eip == TEST_RETURN && cpu.esp == TEST_STACK + 4u);

    puts("win32_hle_winmm: PASS");
    return 0;
}
