#include "../recomp_pcrecomp_abi_guestmem.h"

#include <assert.h>
#include <stdio.h>

static void lifted_callee(CPU *c)
{
    c->eax += 2u;
    c->esp += 4u;
}

static void lifted_caller(CPU *c)
{
    c->eax = 1u;
    push32(c, 0x004000F0u);
    dispatch(c, 0x00400020u);
    c->eax += 1u;
}

static void lifted_memory(CPU *c)
{
    c->eax = rd32(c, c->ecx + 4u);
    c->eax += 5u;
    wr32(c, c->ecx + 4u, c->eax);
}

static void lifted_atomic(CPU *c)
{
    c->eax = atomic_xadd32(c, c->ecx, 3u);
}

static void lifted_fs_registration(CPU *c)
{
    const uint32_t previous = FS_RD32(c, 0u);
    FS_WR32(c, 0u, c->ebx);
    c->eax = previous;
}

static void lifted_todo(CPU *c)
{
    RECOMP_TODO(0x00400030u, "test unsupported instruction");
    c->eax = 0xFFFFFFFFu;
}

int main(void)
{
    uint8_t arena[256] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdRecompEntry entries[6];
    StrongholdRecompDispatch dispatch_table;

    assert(stronghold_guest_memory_init(
        &memory, arena, 0x00400000u, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_dispatch_init(&dispatch_table, entries, 6u));
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch_table));

    assert(stronghold_recomp_bind(&dispatch_table, 0x00400010u, lifted_caller) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(&dispatch_table, 0x00400020u, lifted_callee) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(&dispatch_table, 0x00400030u, lifted_todo) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(&dispatch_table, 0x00400040u, lifted_memory) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(&dispatch_table, 0x00400050u, lifted_atomic) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_recomp_bind(
        &dispatch_table, 0x00400060u, lifted_fs_registration) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);

    cpu.eip = 0x00400010u;
    cpu.esp = 0x00400080u;
    assert(stronghold_recomp_step(&dispatch_table, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 4u);
    assert(cpu.esp == 0x00400080u);
    assert(cpu.dispatch_depth == 0u);

    cpu.ecx = 0x004000A0u;
    wr32(&cpu, cpu.ecx + 4u, 0x1234u);
    cpu.eip = 0x00400040u;
    assert(stronghold_recomp_step(&dispatch_table, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 0x1239u);
    assert(rd32(&cpu, cpu.ecx + 4u) == 0x1239u);

    wr32(&cpu, cpu.ecx, 10u);
    cpu.eip = 0x00400050u;
    assert(stronghold_recomp_step(&dispatch_table, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.eax == 10u);
    assert(rd32(&cpu, cpu.ecx) == 13u);

    cpu.fs_base = 0x004000C0u;
    cpu.eip = 0x00400060u;
    cpu.ebx = 0xFFFFFFFFu;
    assert(stronghold_guest_write32(&memory, cpu.fs_base, 0x004000F0u));
    assert(stronghold_recomp_step(&dispatch_table, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == 0u);
    assert(cpu.eax == 0x004000F0u);
    assert(cpu.fs_exception_list_write_count == 1u);
    assert(cpu.fs_exception_list_last_write_eip == 0x00400060u);
    assert(cpu.fs_exception_list_last_write_value == 0xFFFFFFFFu);
    assert(cpu.fs_exception_list_last_write_esp == cpu.esp);
    assert(cpu.fs_exception_list_last_write_ebp == cpu.ebp);
    uint32_t fs_head = 0u;
    assert(stronghold_guest_read32(&memory, cpu.fs_base, &fs_head));
    assert(fs_head == 0xFFFFFFFFu);
    assert(cpu.fs_exception_list_trace_count == 1u);
    assert(cpu.fs_exception_list_trace[0].eip == 0x00400060u);
    assert(cpu.fs_exception_list_trace[0].value == 0xFFFFFFFFu);

    /* A generic guest-memory store to the TIB head must be traced too; it
     * need not originate from an FS-segment instruction. */
    cpu.eip = 0x00400061u;
    wr32(&cpu, cpu.fs_base, 0xDEADBEEFu);
    assert(cpu.fs_exception_list_trace_count == 2u);
    assert(cpu.fs_exception_list_trace[1].eip == 0x00400061u);
    assert(cpu.fs_exception_list_trace[1].value == 0xDEADBEEFu);

    /* Capture the value read by a PE32 FS:[0] prologue and the stack write
     * that materializes its registration record's Next field. */
    assert(stronghold_guest_write32(&memory, cpu.fs_base + 4u, 0x00400100u));
    assert(stronghold_guest_write32(&memory, cpu.fs_base + 8u, 0x00400000u));
    cpu.eip = 0x0053F389u;
    uint32_t observed_head = 0u;
    assert(stronghold_x86_fs_read32(&cpu, 0u, &observed_head));
    assert(observed_head == 0xDEADBEEFu);
    assert(cpu.fs_exception_list_read_trace_count == 2u);
    assert(cpu.fs_exception_list_read_trace[1].eip == 0x0053F389u);
    cpu.esp = 0x004000F0u;
    wr32(&cpu, cpu.esp, 0x02001060u);
    assert(cpu.seh_registration_store_trace_count == 1u);
    assert(cpu.seh_registration_store_trace[0].address == 0x004000F0u);
    assert(cpu.seh_registration_store_trace[0].value == 0x02001060u);

    cpu.exception_code = 0u;
    cpu.eip = 0x00400030u;
    assert(stronghold_recomp_step(&dispatch_table, &cpu) ==
           STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_UNSUPPORTED);
    /* The FS registration test deliberately replaced EAX with the prior FS:[0] head. */
    assert(cpu.eax == 0x004000F0u);

    puts("pcrecomp_guestmem_abi: PASS");
    return 0;
}
