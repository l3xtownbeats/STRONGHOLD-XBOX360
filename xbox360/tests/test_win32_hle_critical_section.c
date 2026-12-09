#include "win32_hle.h"
#include "win32_imports.h"
#include "recomp_dispatch.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void bind_api(StrongholdWin32ImportTable *imports,
                     StrongholdRecompDispatch *dispatch,
                     const char *name, uint32_t va,
                     StrongholdRecompFunction function)
{
    assert(stronghold_win32_import_bind_name(
        imports, "KERNEL32.dll", name, va) == STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_recomp_bind(dispatch, va, function) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
}

static void invoke(StrongholdX86CpuState *cpu, StrongholdGuestMemory *memory,
                   const StrongholdRecompDispatch *dispatch, uint32_t va,
                   uint32_t stack, uint32_t return_va,
                   const uint32_t *args, size_t count)
{
    assert(stronghold_guest_write32(memory, stack, return_va));
    for (size_t i = 0u; i < count; ++i)
        assert(stronghold_guest_write32(
            memory, stack + 4u + (uint32_t)i * 4u, args[i]));
    cpu->eip = va;
    cpu->gpr[STRONGHOLD_X86_ESP] = stack;
    assert(stronghold_recomp_step(dispatch, cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu->eip == return_va);
    assert(cpu->gpr[STRONGHOLD_X86_ESP] ==
           stack + 4u + (uint32_t)count * 4u);
}

static uint32_t read32(StrongholdGuestMemory *memory, uint32_t address)
{
    uint32_t value = 0u;
    assert(stronghold_guest_read32(memory, address, &value));
    return value;
}

int main(void)
{
    uint8_t arena[256] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    StrongholdWin32ImportBinding import_storage[5];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[5];
    StrongholdRecompDispatch dispatch;
    const uint32_t cs = 0x00400040u;
    const uint32_t stack = 0x00400080u;
    const uint32_t ret = 0x004000C0u;
    uint32_t args[1];

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    assert(stronghold_win32_import_table_init(&imports, import_storage, 5u));
    assert(stronghold_recomp_dispatch_init(&dispatch, dispatch_storage, 5u));
    bind_api(&imports, &dispatch, "InitializeCriticalSection", 0x00400010u,
             stronghold_win32_hle_initialize_critical_section);
    bind_api(&imports, &dispatch, "DeleteCriticalSection", 0x00400014u,
             stronghold_win32_hle_delete_critical_section);
    bind_api(&imports, &dispatch, "EnterCriticalSection", 0x00400018u,
             stronghold_win32_hle_enter_critical_section);
    bind_api(&imports, &dispatch, "LeaveCriticalSection", 0x0040001Cu,
             stronghold_win32_hle_leave_critical_section);
    bind_api(&imports, &dispatch, "CreateMutexA", 0x00400020u,
             stronghold_win32_hle_create_mutex_a);

    stronghold_x86_cpu_reset(&cpu);
    cpu.host_context = &context;
    cpu.thread_id = 42u;
    args[0] = cs;
    invoke(&cpu, &memory, &dispatch, 0x00400010u, stack, ret, args, 1u);
    assert(read32(&memory, cs) == 0u);
    assert(read32(&memory, cs + 4u) == UINT32_MAX);
    assert(read32(&memory, cs + 8u) == 0u);
    assert(read32(&memory, cs + 12u) == 0u);
    assert(read32(&memory, cs + 16u) == 0u);
    assert(read32(&memory, cs + 20u) == 0u);

    invoke(&cpu, &memory, &dispatch, 0x00400018u, stack, ret, args, 1u);
    assert(read32(&memory, cs + 4u) == 0u);
    assert(read32(&memory, cs + 8u) == 1u);
    assert(read32(&memory, cs + 12u) == 42u);
    invoke(&cpu, &memory, &dispatch, 0x00400018u, stack, ret, args, 1u);
    assert(read32(&memory, cs + 4u) == 1u);
    assert(read32(&memory, cs + 8u) == 2u);
    invoke(&cpu, &memory, &dispatch, 0x0040001Cu, stack, ret, args, 1u);
    assert(read32(&memory, cs + 4u) == 0u);
    assert(read32(&memory, cs + 8u) == 1u);
    invoke(&cpu, &memory, &dispatch, 0x0040001Cu, stack, ret, args, 1u);
    assert(read32(&memory, cs + 4u) == UINT32_MAX);
    assert(read32(&memory, cs + 8u) == 0u);
    assert(read32(&memory, cs + 12u) == 0u);
    assert(context.critical_section_diagnostics.initialize_calls == 1u);
    assert(context.critical_section_diagnostics.initialize_successes == 1u);
    assert(context.critical_section_diagnostics.initialize_failures == 0u);
    assert(context.critical_section_diagnostics.active_slots == 1u);
    assert(context.critical_section_diagnostics.leave_calls == 2u);
    assert(context.critical_section_diagnostics.leave_failures == 0u);
    assert(context.critical_section_diagnostics.leave_last_guest_address == cs);
    assert(context.critical_section_diagnostics.leave_last_slot_found == 1u);
    assert(context.critical_section_diagnostics.leave_last_owner_thread_id == 0u);
    assert(context.critical_section_diagnostics.leave_last_recursion_count == 0u);
    assert(context.critical_section_diagnostics.leave_last_failure_reason == 0u);

    invoke(&cpu, &memory, &dispatch, 0x00400014u, stack, ret, args, 1u);
    for (uint32_t offset = 0u; offset < 24u; offset += 4u)
        assert(read32(&memory, cs + offset) == 0u);

    cpu.exception_code = 0u;
    invoke(&cpu, &memory, &dispatch, 0x00400018u, stack, ret, args, 1u);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
    cpu.exception_code = 0u;
    invoke(&cpu, &memory, &dispatch, 0x0040001Cu, stack, ret, args, 1u);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);
    assert(context.critical_section_diagnostics.leave_calls == 3u);
    assert(context.critical_section_diagnostics.leave_failures == 1u);
    assert(context.critical_section_diagnostics.leave_last_guest_address == cs);
    assert(context.critical_section_diagnostics.leave_last_slot_found == 0u);
    assert(context.critical_section_diagnostics.leave_last_failure_reason == 1u);
    assert(context.critical_section_diagnostics.leave_last_memory_read_mask == 0x3Fu);
    assert(context.critical_section_diagnostics.leave_last_memory_words[0] == 0u);
    assert(context.critical_section_diagnostics.leave_last_memory_words[1] == 0u);
    assert(context.critical_section_diagnostics.initialize_guest_addresses[0] == cs);
    assert(context.critical_section_diagnostics.delete_calls == 1u);
    assert(context.critical_section_diagnostics.delete_failures == 0u);
    assert(context.critical_section_diagnostics.delete_last_guest_address == cs);
    assert(context.critical_section_diagnostics.delete_last_slot_found == 1u);
    assert(context.critical_section_diagnostics.delete_last_failure_reason == 0u);

    /* CRT lowio may unwind before its per-descriptor lock was entered.
     * Only the exact zeroed lock slot in the guest lowio table is tolerated. */
    const size_t lowio_arena_size = 0x009BE400u;
    uint8_t *const lowio_arena =
        (uint8_t *)calloc(1u, lowio_arena_size);
    assert(lowio_arena != NULL);
    StrongholdGuestMemory lowio_memory;
    StrongholdWin32HleContext lowio_context;
    StrongholdX86CpuState lowio_cpu;
    const uint32_t lowio_memory_base = 0x01642000u;
    const uint32_t lowio_stack = 0x01642080u;
    const uint32_t lowio_return = 0x016420A0u;
    const uint32_t lowio_table = 0x02000218u;
    const uint32_t lowio_lock = lowio_table + 12u;
    assert(stronghold_guest_memory_init(
        &lowio_memory, lowio_arena, lowio_memory_base, lowio_arena_size));
    assert(stronghold_win32_hle_context_init(
        &lowio_context, &lowio_memory));
    /* Descriptor count is still zero during the observed CRT startup fault. */
    assert(read32(&lowio_memory, 0x016420C8u) == 0u);
    assert(stronghold_guest_write32(
        &lowio_memory, 0x016420E0u, lowio_table));
    stronghold_x86_cpu_reset(&lowio_cpu);
    lowio_cpu.host_context = &lowio_context;
    lowio_cpu.thread_id = 42u;
    args[0] = lowio_lock;
    invoke(&lowio_cpu, &lowio_memory, &dispatch, 0x0040001Cu,
           lowio_stack, lowio_return, args, 1u);
    assert(lowio_cpu.exception_code == 0u);
    assert(lowio_context.critical_section_diagnostics.leave_calls == 1u);
    assert(lowio_context.critical_section_diagnostics.leave_failures == 0u);
    assert(lowio_context.critical_section_diagnostics
               .leave_uninitialized_lowio_ignored == 1u);
    assert(lowio_context.critical_section_diagnostics
               .leave_last_failure_reason == 7u);
    for (uint32_t offset = 0u; offset < 24u; offset += 4u)
        assert(read32(&lowio_memory, lowio_lock + offset) == 0u);
    free(lowio_arena);

    /* Kernel32 CreateMutexA must preserve all nonvolatile x86 registers. */
    const uint32_t mutex_args[3] = {0u, 0u, 0u};
    cpu.ebp = 0xA1B2C3D4u;
    invoke(&cpu, &memory, &dispatch, 0x00400020u, stack, ret,
           mutex_args, 3u);
    assert(cpu.ebp == 0xA1B2C3D4u);
    assert(cpu.eax >= 0xE2000000u);

    puts("win32_hle_critical_section: PASS");
    return 0;
}
