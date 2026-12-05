#include "win32_hle.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    uint8_t arena[64] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32HleContext context;
    StrongholdX86CpuState cpu;

    assert(stronghold_guest_memory_init(&memory, arena, 0x00400000u,
                                        sizeof(arena)));
    assert(stronghold_win32_hle_context_init(&context, &memory));
    stronghold_x86_cpu_reset(&cpu);
    cpu.host_context = &context;
    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    cpu.eip = 0x00401000u;
    context.last_error = 0x00000005u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00402000u));
    stronghold_win32_hle_get_last_error(&cpu);
    assert(cpu.gpr[STRONGHOLD_X86_EAX] == 5u);
    assert(cpu.eip == 0x00402000u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x00400024u);

    cpu.gpr[STRONGHOLD_X86_ESP] = 0x00400020u;
    assert(stronghold_guest_write32(&memory, 0x00400020u, 0x00403000u));
    assert(stronghold_guest_write32(&memory, 0x00400024u, 0xDEADBEEFu));
    stronghold_win32_hle_set_last_error(&cpu);
    assert(context.last_error == 0xDEADBEEFu);
    assert(cpu.eip == 0x00403000u);
    assert(cpu.gpr[STRONGHOLD_X86_ESP] == 0x00400028u);

    cpu.host_context = NULL;
    cpu.exception_code = 0u;
    stronghold_win32_hle_get_last_error(&cpu);
    assert(cpu.exception_code == STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION);

    assert(!stronghold_win32_hle_context_init(NULL, &memory));
    assert(!stronghold_win32_hle_context_init(&context, NULL));
    puts("win32_hle: PASS");
    return 0;
}
