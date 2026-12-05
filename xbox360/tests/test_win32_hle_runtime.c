#include "win32_hle_runtime.h"
#include "recomp_call.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static size_t timer_callback_calls;

static void test_guest_timer_callback(StrongholdX86CpuState *cpu)
{
    ++timer_callback_calls;
    if (cpu == NULL || cpu->memory == NULL ||
        !stronghold_x86_ret32(cpu, cpu->memory, 20u)) {
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
    }
}

int main(void)
{
    uint8_t arena[128] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleRuntime runtime;
    StrongholdPe32Image empty_image = { 0 };
    StrongholdX86CpuState cpu;
    StrongholdPe32Import imports[2];
    StrongholdPe32Import missing[2];
    size_t missing_count = 0u;
    size_t unresolved = SIZE_MAX;
    const uint32_t base = STRONGHOLD_WIN32_HLE_DEFAULT_STUB_BASE;
    const uint32_t stride = STRONGHOLD_WIN32_HLE_DEFAULT_STUB_STRIDE;

    assert(stronghold_guest_memory_init(&memory, arena, 0x1000u,
                                        sizeof(arena)));
    assert(stronghold_win32_hle_runtime_init(
        &runtime, &memory, base, stride) == STRONGHOLD_WIN32_HLE_RUNTIME_OK);
    assert(runtime.imports.count == STRONGHOLD_WIN32_HLE_RUNTIME_EXPORTS);
    assert(runtime.imports.capacity ==
           STRONGHOLD_WIN32_HLE_RUNTIME_EXPORTS);
    assert(runtime.dispatch.count == STRONGHOLD_WIN32_HLE_RUNTIME_EXPORTS);
    assert(runtime.dispatch.capacity ==
           STRONGHOLD_WIN32_HLE_RUNTIME_MAX_DISPATCH_ENTRIES);

    empty_image.image_base = 0x1000u;
    assert(stronghold_win32_hle_runtime_bind_image(
        &runtime, &empty_image, &unresolved) == STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved == SIZE_MAX);

    memset(imports, 0, sizeof(imports));
    (void)strcpy(imports[0].module, "KERNEL32.dll");
    (void)strcpy(imports[0].name, "GetLastError");
    imports[0].iat_guest_va = 0x1020u;
    (void)strcpy(imports[1].module, "KERNEL32.dll");
    (void)strcpy(imports[1].name, "CreateFileA");
    imports[1].iat_guest_va = 0x1024u;
    assert(stronghold_guest_write32(&memory, 0x1020u, 0xAAAAAAAAu));
    assert(stronghold_guest_write32(&memory, 0x1024u, 0xBBBBBBBBu));

    /* Unsupported import fails closed; first IAT slot is not partially bound. */
    assert(stronghold_win32_hle_runtime_bind_imports(
        &runtime, imports, 2u, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_UNRESOLVED);
    assert(unresolved == 1u);
    {
        uint32_t value = 0u;
        assert(stronghold_guest_read32(&memory, 0x1020u, &value));
        assert(value == 0xAAAAAAAAu);
        assert(stronghold_guest_read32(&memory, 0x1024u, &value));
        assert(value == 0xBBBBBBBBu);
    }

    /* Runtime-level audit preserves both unresolved names and ordinals. */
    memset(imports, 0, sizeof(imports));
    (void)strcpy(imports[0].module, "USER32.dll");
    (void)strcpy(imports[0].name, "CreateWindowExA");
    (void)strcpy(imports[1].module, "KERNEL32.dll");
    imports[1].by_ordinal = true;
    imports[1].ordinal = 77u;
    assert(stronghold_win32_audit_pe_imports(
        imports, 2u, &runtime.imports, missing, 2u, &missing_count) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(missing_count == 2u);
    assert(strcmp(missing[0].name, "CreateWindowExA") == 0);
    assert(missing[1].by_ordinal && missing[1].ordinal == 77u);

    memset(imports, 0, sizeof(imports));
    (void)strcpy(imports[0].module, "KERNEL32.dll");
    (void)strcpy(imports[0].name, "GetLastError");
    imports[0].iat_guest_va = 0x1020u;
    assert(stronghold_win32_hle_runtime_bind_imports(
        &runtime, imports, 1u, &unresolved) == STRONGHOLD_WIN32_IMPORT_OK);
    {
        uint32_t value = 0u;
        assert(stronghold_guest_read32(&memory, 0x1020u, &value));
        assert(value == base);
    }

    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_win32_hle_runtime_attach_cpu(&runtime, &cpu));
    assert(runtime.context.clock_read != NULL);
    assert(runtime.context.invoke_guest_timer ==
           stronghold_clock_hle_guest_dispatch_timer);
    assert(runtime.context.timer_user == &runtime.timer_dispatcher);
    size_t callbacks_dispatched = 99u;
    assert(stronghold_win32_hle_runtime_pump_timers(
        &runtime, &callbacks_dispatched));
    assert(callbacks_dispatched == 0u);

    /* The same dispatch table has headroom for recovered game functions and
     * executes WinMM guest callbacks on a private CPU snapshot. */
    const uint32_t timer_callback_va = 0x00407000u;
    assert(stronghold_win32_hle_runtime_register_guest_function(
        &runtime, timer_callback_va,
        test_guest_timer_callback) == STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_win32_hle_runtime_register_guest_function(
        &runtime, timer_callback_va,
        test_guest_timer_callback) == STRONGHOLD_RECOMP_DISPATCH_DUPLICATE);
    timer_callback_calls = 0u;
    runtime.context.timers[0] = (StrongholdWin32HleTimer){
        .id = 1u,
        .callback_va = timer_callback_va,
        .user = 0xAABBCCDDu,
        .delay_ms = 50u,
        .next_due_us = 0u,
        .active = true
    };
    cpu.esp = 0x1080u;
    assert(stronghold_win32_hle_runtime_pump_timers(
        &runtime, &callbacks_dispatched));
    assert(callbacks_dispatched == 1u);
    assert(timer_callback_calls == 1u);
    assert(cpu.esp == 0x1080u);
    assert(cpu.exception_code == 0u);
    runtime.context.last_error = 0x12345678u;
    cpu.esp = 0x1008u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00401234u));
    cpu.eip = base;
    assert(stronghold_recomp_step(&runtime.dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 0x12345678u);
    assert(cpu.eip == 0x00401234u);
    assert(cpu.esp == 0x100Cu);
    assert(cpu.exception_code == 0u);

    /* The composed runtime now dispatches the platform-backed clock API. */
    cpu.esp = 0x1008u;
    assert(stronghold_guest_write32(&memory, cpu.esp, 0x00405678u));
    cpu.eip = base + STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS * stride;
    assert(stronghold_recomp_step(&runtime.dispatch, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax != 0u);
    assert(cpu.eip == 0x00405678u);
    assert(cpu.esp == 0x100Cu);
    assert(cpu.exception_code == 0u);

    puts("win32_hle_runtime: PASS");
    return 0;
}
