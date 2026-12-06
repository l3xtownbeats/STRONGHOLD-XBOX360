#include "win32_hle.h"
#include "win32_hle_registry.h"
#include "win32_imports.h"
#include "recomp_cpu.h"
#include "recomp_dispatch.h"
#include "guest_memory.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    GUEST_BASE = 0x00400000u,
    GUEST_SIZE = 0x4000u,
    STACK_VA = 0x00401000u,
    RETURN_VA = 0x00402000u
};

typedef struct {
    uint32_t delay_calls;
    uint32_t yield_calls;
    uint32_t last_delay_ms;
    bool delay_success;
} FakeScheduler;

static bool fake_delay_ms(void *user, uint32_t milliseconds)
{
    FakeScheduler *const scheduler = (FakeScheduler *)user;
    ++scheduler->delay_calls;
    scheduler->last_delay_ms = milliseconds;
    return scheduler->delay_success;
}

static void fake_yield(void *user)
{
    FakeScheduler *const scheduler = (FakeScheduler *)user;
    ++scheduler->yield_calls;
}

static void write32(StrongholdGuestMemory *memory,
                    uint32_t address, uint32_t value)
{
    assert(stronghold_guest_write32(memory, address, value));
}

static uint32_t resolve_import(
    StrongholdWin32ImportTable *imports, const char *name)
{
    StrongholdPe32Import probe = {0};
    uint32_t stub_va = 0u;
    (void)strcpy(probe.module, "KERNEL32.dll");
    (void)strcpy(probe.name, name);
    assert(stronghold_win32_import_resolve(imports, &probe, &stub_va));
    return stub_va;
}

static void invoke(
    StrongholdX86CpuState *cpu,
    StrongholdGuestMemory *memory,
    const StrongholdRecompDispatch *dispatch,
    uint32_t stub_va,
    uint32_t argument_count,
    const uint32_t *arguments)
{
    cpu->gpr[STRONGHOLD_X86_ESP] = STACK_VA;
    cpu->exception_code = 0u;
    write32(memory, STACK_VA, RETURN_VA);
    for (uint32_t i = 0u; i < argument_count; ++i)
        write32(memory, STACK_VA + 4u + i * 4u, arguments[i]);
    cpu->eip = stub_va;
    assert(stronghold_recomp_step(dispatch, cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->exception_code == 0u);
    assert(cpu->eip == RETURN_VA);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] ==
           STACK_VA + 4u + argument_count * 4u);
}

int main(void)
{
    uint8_t arena[GUEST_SIZE] = {0};
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    StrongholdWin32ImportBinding import_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[
        STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS];
    StrongholdRecompDispatch dispatch;
    FakeScheduler scheduler = {.delay_success = true};
    size_t registered = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, GUEST_BASE, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    stronghold_win32_hle_set_delay_ms(
        &context, fake_delay_ms, &scheduler);
    stronghold_win32_hle_set_yield(&context, fake_yield, &scheduler);
    assert(stronghold_win32_import_table_init(
        &imports, import_storage, STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    assert(stronghold_recomp_dispatch_init(
        &dispatch, dispatch_storage, STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));
    cpu.host_context = &context;
    cpu.thread_id = 1u;

    assert(stronghold_win32_hle_register_implemented(
        &imports, &dispatch, STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE,
        STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE, &registered) ==
        STRONGHOLD_WIN32_HLE_REGISTRY_OK);
    assert(registered == STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS);

    const uint32_t sleep_va = resolve_import(&imports, "Sleep");
    const uint32_t sleep_ex_va = resolve_import(&imports, "SleepEx");
    const uint32_t switch_va = resolve_import(&imports, "SwitchToThread");

    const uint32_t sleep_args[1] = {250u};
    invoke(&cpu, &memory, &dispatch, sleep_va, 1u, sleep_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(scheduler.delay_calls == 1u);
    assert(scheduler.last_delay_ms == 250u);
    assert(context.tls_threads[0].last_error == 0u);

    /* A failed backend delay is not silently reported as successful. */
    scheduler.delay_success = false;
    const uint32_t failed_sleep_args[1] = {40u};
    invoke(&cpu, &memory, &dispatch, sleep_va, 1u, failed_sleep_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(scheduler.delay_calls == 2u);
    assert(context.tls_threads[0].last_error == 120u); /* ERROR_CALL_NOT_IMPLEMENTED */

    /* Alertable SleepEx is deliberately fail-closed until APC delivery exists. */
    const uint32_t alertable_sleep_args[2] = {15u, 1u};
    invoke(&cpu, &memory, &dispatch, sleep_ex_va, 2u, alertable_sleep_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(scheduler.delay_calls == 2u);
    assert(context.tls_threads[0].last_error == 50u); /* ERROR_NOT_SUPPORTED */

    scheduler.delay_success = true;
    const uint32_t normal_sleep_ex_args[2] = {20u, 0u};
    invoke(&cpu, &memory, &dispatch, sleep_ex_va, 2u, normal_sleep_ex_args);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(scheduler.delay_calls == 3u);
    assert(scheduler.last_delay_ms == 20u);
    assert(context.tls_threads[0].last_error == 0u);

    invoke(&cpu, &memory, &dispatch, switch_va, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 1u);
    assert(scheduler.yield_calls == 1u);
    assert(context.tls_threads[0].last_error == 0u);

    stronghold_win32_hle_set_yield(&context, NULL, NULL);
    invoke(&cpu, &memory, &dispatch, switch_va, 0u, NULL);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0u);
    assert(scheduler.yield_calls == 1u);
    assert(context.tls_threads[0].last_error == 120u);

    puts("win32_hle_sleep: PASS");
    return 0;
}
