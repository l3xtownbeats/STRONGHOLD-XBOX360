#include "recomp_pcrecomp_abi_guestmem.h"
#include "stronghold_hd_leaf_0054AAC5.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

void L_0054AAC5(CPU *cpu);

enum {
    ARENA_SIZE = 0x2000,
    GUEST_BASE = 0x00400000u,
    STACK_VA = 0x00400100u,
    LEFT_VA = 0x00400400u,
    RIGHT_VA = 0x00400800u,
    RETURN_VA = 0x00401F00u,
    FUNCTION_VA = 0x0054AAC5u,
    OLD_EBP = 0xDEADBEEFu,
    MAX_WORDS = 256
};

typedef struct {
    uint8_t arena[ARENA_SIZE];
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdRecompEntry entries[1];
    StrongholdRecompDispatch dispatch;
} Fixture;

static void fixture_init(Fixture *f, const uint16_t *left, size_t left_count,
                         const uint16_t *right, size_t right_count,
                         uint32_t limit, uint32_t left_address)
{
    memset(f, 0, sizeof(*f));
    assert(stronghold_guest_memory_init(
        &f->memory, f->arena, GUEST_BASE, sizeof(f->arena)));
    stronghold_x86_cpu_reset(&f->cpu);
    assert(stronghold_recomp_dispatch_init(&f->dispatch, f->entries, 1u) != 0);
    assert(stronghold_x86_cpu_bind_runtime(
        &f->cpu, &f->memory, &f->dispatch));
    f->cpu.eip = FUNCTION_VA;
    f->cpu.esp = STACK_VA;
    f->cpu.ebp = OLD_EBP;
    f->cpu.ecx = 0xCCCCCCCCu;
    f->cpu.edx = 0xDDDDDDDDu;
    assert(stronghold_guest_write32(&f->memory, STACK_VA, RETURN_VA));
    assert(stronghold_guest_write32(&f->memory, STACK_VA + 4u, left_address));
    assert(stronghold_guest_write32(&f->memory, STACK_VA + 8u, RIGHT_VA));
    assert(stronghold_guest_write32(&f->memory, STACK_VA + 12u, limit));
    for (size_t i = 0u; i < left_count; ++i)
        assert(stronghold_guest_write16(
            &f->memory, left_address + (uint32_t)(i * 2u), left[i]));
    for (size_t i = 0u; i < right_count; ++i)
        assert(stronghold_guest_write16(
            &f->memory, RIGHT_VA + (uint32_t)(i * 2u), right[i]));
}

static void compare_case(const uint16_t *left, size_t left_count,
                         const uint16_t *right, size_t right_count,
                         uint32_t limit, uint32_t left_address)
{
    Fixture manual, generated;
    fixture_init(&manual, left, left_count, right, right_count, limit, left_address);
    fixture_init(&generated, left, left_count, right, right_count, limit, left_address);

    stronghold_hd_leaf_0054AAC5(&manual.cpu);
    L_0054AAC5(&generated.cpu);

    assert(memcmp(manual.cpu.gpr, generated.cpu.gpr, sizeof(manual.cpu.gpr)) == 0);
    assert(manual.cpu.eip == generated.cpu.eip);
    assert(manual.cpu.cf == generated.cpu.cf);
    assert(manual.cpu.zf == generated.cpu.zf);
    assert(manual.cpu.sf == generated.cpu.sf);
    assert(manual.cpu.of == generated.cpu.of);
    assert(manual.cpu.pf == generated.cpu.pf);
    assert(manual.cpu.af == generated.cpu.af);
    assert(stronghold_x86_eflags_pack(&manual.cpu) ==
           stronghold_x86_eflags_pack(&generated.cpu));
    assert(manual.cpu.exception_code == generated.cpu.exception_code);
    assert(memcmp(manual.arena, generated.arena, sizeof(manual.arena)) == 0);
}

static uint32_t rng_state = 0xC001D00Du;
static uint32_t next_random(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

int main(void)
{
    static const uint16_t equal_a[] = { 0x0041u, 0x0042u, 0u };
    static const uint16_t equal_b[] = { 0x0041u, 0x0042u, 0u };
    static const uint16_t mismatch[] = { 0x0041u, 0x0043u, 0u };
    static const uint16_t b_nul[] = { 0x0042u, 0u };
    static const uint16_t a_nul[] = { 0x0041u, 0u };
    static const uint16_t nul[] = { 0u };
    static const uint16_t high_nul[] = { 0x8000u, 0u };
    static const uint16_t low_nul[] = { 0x7FFFu, 0u };

    compare_case(NULL, 0u, NULL, 0u, 0u, UINT32_MAX);
    compare_case(equal_a, 3u, equal_b, 3u, 6u, LEFT_VA);
    compare_case(b_nul, 2u, a_nul, 2u, 6u, LEFT_VA);
    compare_case(equal_a, 3u, mismatch, 3u, 6u, LEFT_VA);
    compare_case(nul, 1u, a_nul, 2u, 6u, LEFT_VA);
    compare_case(high_nul, 2u, low_nul, 2u, 1u, LEFT_VA);

    /* Deterministic randomized differential corpus. Buffers include a NUL
       terminator and remain inside the mapped guest arena. */
    for (unsigned trial = 0u; trial < 2000u; ++trial) {
        uint16_t left[MAX_WORDS], right[MAX_WORDS];
        const size_t count = 1u + (next_random() % 128u);
        for (size_t i = 0u; i < count; ++i) {
            left[i] = (uint16_t)(next_random() & 0xFFFFu);
            right[i] = (uint16_t)(next_random() & 0xFFFFu);
        }
        left[count - 1u] = 0u;
        right[count - 1u] = 0u;
        const uint32_t limit = next_random() % (uint32_t)(count + 2u);
        compare_case(left, count, right, count, limit, LEFT_VA);
    }

    /* Both implementations must report the same guest-memory fault. */
    compare_case(NULL, 0u, a_nul, 2u, 1u,
                 GUEST_BASE + ARENA_SIZE - 1u);

    puts("pcrecomp-generated Stronghold leaf differential: PASS (2007 cases)");
    return 0;
}
