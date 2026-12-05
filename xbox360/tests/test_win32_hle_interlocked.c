#include "win32_hle.h"
#include "win32_imports.h"
#include "recomp_dispatch.h"

#include <assert.h>
#include <stdio.h>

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

int main(void)
{
    uint8_t arena[256] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;
    StrongholdWin32ImportBinding import_storage[3];
    StrongholdWin32ImportTable imports;
    StrongholdRecompEntry dispatch_storage[3];
    StrongholdRecompDispatch dispatch;
    const uint32_t target = 0x00400040u;
    const uint32_t stack = 0x00400080u;
    const uint32_t ret = 0x004000C0u;
    uint32_t args[2], value = 0u;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    assert(stronghold_win32_import_table_init(&imports, import_storage, 3u));
    assert(stronghold_recomp_dispatch_init(&dispatch, dispatch_storage, 3u));
    bind_api(&imports, &dispatch, "InterlockedIncrement", 0x00400010u,
             stronghold_win32_hle_interlocked_increment);
    bind_api(&imports, &dispatch, "InterlockedDecrement", 0x00400014u,
             stronghold_win32_hle_interlocked_decrement);
    bind_api(&imports, &dispatch, "InterlockedExchange", 0x00400018u,
             stronghold_win32_hle_interlocked_exchange);

    stronghold_x86_cpu_reset(&cpu);
    cpu.host_context = &context;
    assert(stronghold_guest_write32(&memory, target, 0x7FFFFFFFu));

    args[0] = target;
    invoke(&cpu, &memory, &dispatch, 0x00400010u, stack, ret, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x80000000u);
    assert(stronghold_guest_read32(&memory, target, &value) &&
           value == 0x80000000u);

    invoke(&cpu, &memory, &dispatch, 0x00400014u, stack, ret, args, 1u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x7FFFFFFFu);
    assert(stronghold_guest_read32(&memory, target, &value) &&
           value == 0x7FFFFFFFu);

    args[1] = 0x12345678u;
    invoke(&cpu, &memory, &dispatch, 0x00400018u, stack, ret, args, 2u);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 0x7FFFFFFFu);
    assert(stronghold_guest_read32(&memory, target, &value) &&
           value == 0x12345678u);

    puts("win32_hle_interlocked: PASS");
    return 0;
}
