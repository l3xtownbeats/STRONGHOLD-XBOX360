#include "win32_seh.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "guest_memory.h"

static void put_record(
    StrongholdGuestMemory *memory,
    uint32_t frame_va,
    uint32_t next_va,
    uint32_t handler_va)
{
    assert(stronghold_guest_write32(memory, frame_va, next_va));
    assert(stronghold_guest_write32(
        memory, frame_va + 4u, handler_va));
}

int main(void)
{
    uint8_t arena[0x4000] = { 0u };
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdWin32SehRegistrationRecord records[2] = {
        { 0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu },
        { 0xDDDDDDDDu, 0xEEEEEEEEu, 0xFFFFFFFFu }
    };
    size_t record_count = 99u;
    enum {
        GUEST_BASE = 0x00400000u,
        TIB_VA = 0x00401000u,
        FRAME_ONE = 0x00402000u,
        FRAME_TWO = 0x00402100u,
        HANDLER_ONE = 0x00400500u,
        HANDLER_TWO = 0x00400600u
    };

    assert(stronghold_guest_memory_init(
        &memory, arena, GUEST_BASE, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    cpu.memory = &memory;
    cpu.fs_base = TIB_VA;
    cpu.esp = 0x00403FF0u;
    assert(stronghold_guest_write32(&memory, TIB_VA + 0x04u, 0x00404000u));
    assert(stronghold_guest_write32(&memory, TIB_VA + 0x08u, 0x00402000u));

    /* A fresh NT_TIB has the documented empty-chain sentinel and stack bounds. */
    assert(stronghold_x86_fs_write32(
        &cpu, 0u, STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) == STRONGHOLD_WIN32_SEH_WALK_OK);
    assert(record_count == 0u);

    /* Two nested stack records are returned in handler-search order. */
    put_record(&memory, FRAME_ONE, FRAME_TWO, HANDLER_ONE);
    put_record(
        &memory, FRAME_TWO,
        STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END, HANDLER_TWO);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));

    StrongholdWin32SehRegistrationRecord too_small[1] = {
        { 0xAAAAAAAAu, 0xBBBBBBBBu, 0xCCCCCCCCu }
    };
    record_count = 0u;
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, too_small, 1u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CAPACITY);
    assert(record_count == 2u);
    assert(too_small[0].guest_va == 0xAAAAAAAAu);

    record_count = 0u;
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) == STRONGHOLD_WIN32_SEH_WALK_OK);
    assert(record_count == 2u);
    assert(records[0].guest_va == FRAME_ONE);
    assert(records[0].next_guest_va == FRAME_TWO);
    assert(records[0].handler_guest_va == HANDLER_ONE);
    assert(records[1].guest_va == FRAME_TWO);
    assert(records[1].next_guest_va ==
           STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END);
    assert(records[1].handler_guest_va == HANDLER_TWO);
    assert(cpu.exception_code == 0u);

    /* Validly mapped memory outside [StackLimit, StackBase) is not a stack
     * registration record and must fail closed before it is dereferenced. */
    const uint32_t outside_frame = 0x00401F00u;
    put_record(&memory, outside_frame,
        STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END, HANDLER_ONE);
    assert(stronghold_x86_fs_write32(&cpu, 0u, outside_frame));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_FRAME_OUTSIDE_STACK);

    /* Missing or malformed NT_TIB stack bounds prevent any chain walk. */
    assert(stronghold_guest_write32(&memory, TIB_VA + 0x04u, 0u));
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_STACK_BOUNDS_UNAVAILABLE);
    assert(stronghold_guest_write32(&memory, TIB_VA + 0x04u, 0x00404000u));
    cpu.esp = 0x00401FF0u;
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_STACK_BOUNDS_UNAVAILABLE);
    cpu.esp = 0x00403FF0u;

    /* Self-links, backward links and cycles cannot be mistaken for a valid
     * downward-growing x86 stack registration chain. */
    put_record(&memory, FRAME_ONE, FRAME_ONE, HANDLER_ONE);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN);

    /* A 4-byte-aligned successor at +4 overlaps the current Handler field. */
    put_record(&memory, FRAME_ONE, FRAME_ONE + 4u, HANDLER_ONE);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN);

    put_record(&memory, FRAME_ONE, FRAME_TWO, HANDLER_ONE);
    put_record(&memory, FRAME_TWO, FRAME_ONE, HANDLER_TWO);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN);

    /* The walk is strictly bounded even for a syntactically valid chain. */
    for (uint32_t i = 0u;
         i <= STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES;
         ++i) {
        const uint32_t current = FRAME_ONE + i * 8u;
        const uint32_t next = i == STRONGHOLD_WIN32_SEH_MAX_REGISTRATION_FRAMES
            ? STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END
            : current + 8u;
        put_record(&memory, current, next, HANDLER_ONE);
    }
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_TOO_DEEP);
    assert(record_count == 0u);

    /* A record must be 4-byte aligned and fully guest-mapped. */
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE + 1u));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_CORRUPT_CHAIN);
    assert(stronghold_x86_fs_write32(&cpu, 0u, GUEST_BASE + 0x4000u));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);

    /* Handler code pointers must also refer to mapped guest memory. */
    cpu.exception_code = 0u;
    put_record(
        &memory, FRAME_ONE,
        STRONGHOLD_WIN32_SEH_EXCEPTION_CHAIN_END, 0x10000000u);
    assert(stronghold_x86_fs_write32(&cpu, 0u, FRAME_ONE));
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);

    /* Missing FS initialization fails closed at the TIB read. */
    cpu.exception_code = 0u;
    cpu.fs_base = 0u;
    assert(stronghold_win32_seh_walk_registration_chain(
        &cpu, records, 2u, &record_count) ==
        STRONGHOLD_WIN32_SEH_WALK_ACCESS_VIOLATION);
    assert(cpu.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);

    puts("win32_seh: PASS");
    return 0;
}
