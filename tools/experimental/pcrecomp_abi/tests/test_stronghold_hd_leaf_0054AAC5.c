#include "stronghold_hd_leaf_0054AAC5.h"

#include "recomp_pcrecomp_abi_guestmem.h"

#include "guest_memory.h"
#include "recomp_call.h"
#include "recomp_dispatch.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

enum {
    ARENA_SIZE = 0x1000,
    GUEST_BASE = 0x00400000u,
    STACK_VA = 0x00400100u,
    LEFT_VA = 0x00400200u,
    RIGHT_VA = 0x00400300u,
    RETURN_VA = 0x00400F00u,
    FUNCTION_VA = 0x0054AAC5u,
    OLD_EBP = 0xDEADBEEFu
};

typedef struct {
    uint32_t eax;
    uint32_t ecx;
    uint32_t edx;
    uint32_t ebp;
    uint32_t esp;
    uint32_t eip;
    uint32_t exception_code;
    uint32_t remaining_count;
} LeafResult;

static void write_words(StrongholdGuestMemory *memory, uint32_t address,
                        const uint16_t *words, size_t count)
{
    for (size_t i = 0u; i < count; ++i)
        assert(stronghold_guest_write16(memory, address + (uint32_t)(i * 2u),
                                        words[i]));
}

static LeafResult run_leaf(const uint16_t *left, size_t left_count,
                           const uint16_t *right, size_t right_count,
                           uint32_t limit, uint32_t left_address)
{
    uint8_t arena[ARENA_SIZE];
    StrongholdGuestMemory memory;
    StrongholdX86CpuState cpu;
    StrongholdRecompEntry entries[1];
    StrongholdRecompDispatch dispatch;
    LeafResult result;

    memset(arena, 0, sizeof(arena));
    assert(stronghold_guest_memory_init(
        &memory, arena, GUEST_BASE, sizeof(arena)));
    stronghold_x86_cpu_reset(&cpu);
    assert(stronghold_recomp_dispatch_init(&dispatch, entries, 1u));
    assert(stronghold_x86_cpu_bind_runtime(&cpu, &memory, &dispatch));

    cpu.eip = FUNCTION_VA;
    cpu.esp = STACK_VA;
    cpu.ebp = OLD_EBP;
    cpu.ecx = 0xCCCCCCCCu;
    cpu.edx = 0xDDDDDDDDu;

    assert(stronghold_guest_write32(&memory, STACK_VA, RETURN_VA));
    assert(stronghold_guest_write32(&memory, STACK_VA + 4u, left_address));
    assert(stronghold_guest_write32(&memory, STACK_VA + 8u, RIGHT_VA));
    assert(stronghold_guest_write32(&memory, STACK_VA + 12u, limit));

    if (left != NULL)
        write_words(&memory, left_address, left, left_count);
    if (right != NULL)
        write_words(&memory, RIGHT_VA, right, right_count);

    stronghold_hd_leaf_0054AAC5(&cpu);

    result.eax = cpu.eax;
    result.ecx = cpu.ecx;
    result.edx = cpu.edx;
    result.ebp = cpu.ebp;
    result.esp = cpu.esp;
    result.eip = cpu.eip;
    result.exception_code = cpu.exception_code;
    assert(stronghold_guest_read32(&memory, STACK_VA + 12u,
                                   &result.remaining_count));
    return result;
}

static void assert_returned(const LeafResult *result)
{
    assert(result->exception_code == 0u);
    assert(result->ebp == OLD_EBP);
    assert(result->esp == STACK_VA + 4u);
    assert(result->eip == RETURN_VA);
}

int main(void)
{
    static const uint16_t ab_nul[] = { 0x0041u, 0x0042u, 0u };
    static const uint16_t ab_nul_copy[] = { 0x0041u, 0x0042u, 0u };
    static const uint16_t a_c_nul[] = { 0x0041u, 0x0043u, 0u };
    static const uint16_t b_nul[] = { 0x0042u, 0u };
    static const uint16_t a_nul[] = { 0x0041u, 0u };
    static const uint16_t nul[] = { 0u };
    static const uint16_t high_nul[] = { 0x8000u, 0u };
    static const uint16_t low_nul[] = { 0x7FFFu, 0u };
    LeafResult result;

    /* Initial zero count follows the early XOR path without touching either
       string pointer or changing ECX/EDX. */
    result = run_leaf(NULL, 0u, NULL, 0u, 0u, UINT32_MAX);
    assert_returned(&result);
    assert(result.eax == 0u && result.remaining_count == 0u);
    assert(result.ecx == 0xCCCCCCCCu && result.edx == 0xDDDDDDDDu);

    /* Equal strings terminate at the UTF-16 NUL. */
    result = run_leaf(ab_nul, 3u, ab_nul_copy, 3u, 6u, LEFT_VA);
    assert_returned(&result);
    assert(result.eax == 0u && result.ecx == 0u);
    assert(result.edx == RIGHT_VA + 4u && result.remaining_count == 3u);

    /* First-unit mismatch returns the unsigned WCHAR difference. */
    result = run_leaf(b_nul, 2u, a_nul, 2u, 6u, LEFT_VA);
    assert_returned(&result);
    assert(result.eax == 1u && result.ecx == 0x0041u);
    assert(result.edx == RIGHT_VA && result.remaining_count == 5u);

    /* A later mismatch is reached only after one equal UTF-16 unit. */
    result = run_leaf(ab_nul, 3u, a_c_nul, 3u, 6u, LEFT_VA);
    assert_returned(&result);
    assert(result.eax == UINT32_MAX && result.ecx == 0x0043u);
    assert(result.edx == RIGHT_VA + 2u && result.remaining_count == 4u);

    /* A NUL on the left exits before the in-loop right-side comparison, but
       the epilogue still loads the right-side unit to form the return value. */
    result = run_leaf(nul, 1u, a_nul, 2u, 6u, LEFT_VA);
    assert_returned(&result);
    assert(result.eax == (uint32_t)(0u - 0x0041u));
    assert(result.ecx == 0x0041u && result.remaining_count == 5u);

    /* Limit one reaches the final difference after decrementing the count. */
    result = run_leaf(high_nul, 2u, low_nul, 2u, 1u, LEFT_VA);
    assert_returned(&result);
    assert(result.eax == 1u && result.remaining_count == 0u);

    /* An unmapped UTF-16 read traps through guest memory, not a host pointer. */
    result = run_leaf(NULL, 0u, a_nul, 2u, 1u,
                      GUEST_BASE + ARENA_SIZE - 1u);
    assert(result.exception_code == STRONGHOLD_X86_STATUS_ACCESS_VIOLATION);
    assert(result.remaining_count == 0u);
    assert(result.esp == STACK_VA - 4u);

    puts("stronghold_hd_leaf_0054AAC5: PASS");
    return 0;
}
