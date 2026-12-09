#include "pe32_bootstrap.h"
#include "recomp_call.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(
    STRONGHOLD_WIN32_STATUS_PROCESS_EXIT != STRONGHOLD_X86_STATUS_UNSUPPORTED,
    "process exit must not alias an unsupported guest dispatch");

enum {
    TEST_FILE_BYTES = 0x600u,
    TEST_IMAGE_BYTES = 0x3000u,
    TEST_BASE = 0x00400000u,
    TEST_NT_OFFSET = 0x80u,
    TEST_OPTIONAL_OFFSET = 0x98u,
    TEST_SECTION_TABLE_OFFSET = 0x178u,
    TEST_ENTRY_VA = TEST_BASE + 0x1000u
};

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint8_t *make_test_pe(size_t *size_out)
{
    uint8_t *file = (uint8_t *)calloc(TEST_FILE_BYTES, 1u);
    assert(file != NULL);
    *size_out = TEST_FILE_BYTES;

    put16(file, 0x5A4Du);
    put32(file + 0x3Cu, TEST_NT_OFFSET);
    put32(file + TEST_NT_OFFSET, 0x00004550u);

    uint8_t *coff = file + TEST_NT_OFFSET + 4u;
    put16(coff + 0u, STRONGHOLD_PE32_MACHINE_I386);
    put16(coff + 2u, 2u);
    put16(coff + 16u, 224u);

    uint8_t *optional = file + TEST_OPTIONAL_OFFSET;
    put16(optional, 0x010Bu);
    put32(optional + 16u, 0x1000u);
    put32(optional + 20u, 0x1000u);
    put32(optional + 24u, 0x2000u);
    put32(optional + 28u, TEST_BASE);
    put32(optional + 32u, 0x1000u);
    put32(optional + 36u, 0x200u);
    put32(optional + 56u, TEST_IMAGE_BYTES);
    put32(optional + 60u, 0x200u);
    put16(optional + 68u, 2u);
    put32(optional + 92u, 16u);
    put32(optional + 96u + 8u, 0x2000u);
    put32(optional + 96u + 12u, 0x28u);

    uint8_t *text = file + TEST_SECTION_TABLE_OFFSET;
    memcpy(text, ".text", 5u);
    put32(text + 8u, 0x100u);
    put32(text + 12u, 0x1000u);
    put32(text + 16u, 0x200u);
    put32(text + 20u, 0x200u);
    put32(text + 36u, 0x60000020u);
    file[0x200u] = 0xC3u;

    uint8_t *idata = text + 40u;
    memcpy(idata, ".idata", 6u);
    put32(idata + 8u, 0x100u);
    put32(idata + 12u, 0x2000u);
    put32(idata + 16u, 0x200u);
    put32(idata + 20u, 0x400u);
    put32(idata + 36u, 0xC0000040u);

    put32(file + 0x400u, 0x2040u);
    put32(file + 0x40Cu, 0x2030u);
    put32(file + 0x410u, 0x2060u);
    memcpy(file + 0x430u, "KERNEL32.dll", 13u);

    put32(file + 0x440u, 0x2070u);
    put32(file + 0x444u, 0u);
    put32(file + 0x460u, 0x2070u);
    put32(file + 0x464u, 0u);

    put16(file + 0x470u, 0u);
    memcpy(file + 0x472u, "GetTickCount", 13u);
    return file;
}

static void entry_loop(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL)
        return;
    ++cpu->eax;
    cpu->eip = TEST_ENTRY_VA;
}

static void entry_return(StrongholdX86CpuState *cpu)
{
    if (cpu == NULL || cpu->memory == NULL ||
        !stronghold_x86_ret32(cpu, cpu->memory, 0u))
        if (cpu != NULL)
            cpu->exception_code = STRONGHOLD_WIN32_STATUS_ACCESS_VIOLATION;
}

int main(void)
{
    StrongholdPe32Bootstrap bootstrap;
    assert(stronghold_pe32_bootstrap_init(&bootstrap));

    size_t file_size = 0u;
    uint8_t *const pe = make_test_pe(&file_size);
    assert(stronghold_pe32_bootstrap_load(
        &bootstrap, pe, file_size) ==
        STRONGHOLD_PE32_BOOTSTRAP_OK);
    assert(bootstrap.image_loaded);
    assert(bootstrap.imports_resolved);
    assert(stronghold_pe32_bootstrap_entry_point(&bootstrap) == TEST_ENTRY_VA);
    assert(stronghold_pe32_bootstrap_stack_pointer(&bootstrap) != 0u);
    assert(bootstrap.runtime.process_heap_initialized);
    assert(bootstrap.runtime.tib_stack_bounds_initialized);

    uint32_t seeded_guest_export = 0u;
    uint32_t seeded_guest_value = 0u;
    const uint32_t seed_slot = TEST_BASE + 0x2F00u;
    assert(stronghold_pe32_bootstrap_seed_kernel32_export(
        &bootstrap,
        "InitializeCriticalSectionAndSpinCount",
        seed_slot,
        &seeded_guest_export) == STRONGHOLD_PE32_BOOTSTRAP_OK);
    assert(seeded_guest_export != 0u);
    assert(stronghold_guest_read32(
        &bootstrap.memory, seed_slot, &seeded_guest_value));
    assert(seeded_guest_value == seeded_guest_export);
    assert(stronghold_pe32_bootstrap_seed_kernel32_export(
        &bootstrap, "NoSuchKernel32Export", seed_slot + 4u,
        &seeded_guest_value) ==
        STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE);
    assert(stronghold_guest_read32(
        &bootstrap.memory, seed_slot + 4u, &seeded_guest_value));
    assert(seeded_guest_value == 0u);

    /* Match the original CRT's sparse flag table and dense static-CS pool:
     * indices 0 and 2 consume pool slots 0 and 1, respectively. */
    const uint32_t crt_table = TEST_BASE + 0x2200u;
    const uint32_t crt_pool = TEST_BASE + 0x2400u;
    const uint64_t crt_mask = UINT64_C(0x5);
    for (uint32_t i = 0u; i < 4u; ++i) {
        assert(stronghold_guest_write32(
            &bootstrap.memory, crt_table + i * 8u, 0u));
        assert(stronghold_guest_write32(
            &bootstrap.memory, crt_table + i * 8u + 4u,
            (uint32_t)((crt_mask >> i) & UINT64_C(1))));
    }
    uint32_t crt_seeded = 99u;
    assert(stronghold_pe32_bootstrap_seed_static_critical_sections(
        &bootstrap, crt_table, crt_pool, 4u, 8u, crt_mask,
        &crt_seeded) == STRONGHOLD_PE32_BOOTSTRAP_OK);
    assert(crt_seeded == 2u);

    uint32_t crt_pointer = 0u;
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_table, &crt_pointer));
    assert(crt_pointer == crt_pool);
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_table + 8u, &crt_pointer));
    assert(crt_pointer == 0u);
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_table + 16u, &crt_pointer));
    assert(crt_pointer == crt_pool + 24u);
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_table + 24u, &crt_pointer));
    assert(crt_pointer == 0u);

    uint32_t cs_field = 0u;
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_pool, &cs_field));
    assert(cs_field == 0u);
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_pool + 4u, &cs_field));
    assert(cs_field == UINT32_MAX);
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_pool + 8u, &cs_field));
    assert(cs_field == 0u);
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_pool + 12u, &cs_field));
    assert(cs_field == 0u);
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_pool + 16u, &cs_field));
    assert(cs_field == 0u);
    assert(stronghold_guest_read32(
        &bootstrap.memory, crt_pool + 20u, &cs_field));
    assert(cs_field == 0u);

    /* Verify the exact 36-entry bitmap recovered from the locked HD 1.11 PE.
     * The runtime pool is dense: only enabled table entries consume a 24-byte
     * object, in ascending table-index order. */
    const uint32_t original_crt_table = TEST_BASE + 0x2100u;
    const uint32_t original_crt_pool = TEST_BASE + 0x2700u;
    const uint64_t original_crt_mask = UINT64_C(0x000775DB);
    uint32_t original_enabled_count = 0u;
    for (uint32_t i = 0u; i < 36u; ++i) {
        const uint32_t enabled =
            (uint32_t)((original_crt_mask >> i) & UINT64_C(1));
        original_enabled_count += enabled;
        assert(stronghold_guest_write32(
            &bootstrap.memory, original_crt_table + i * 8u, 0u));
        assert(stronghold_guest_write32(
            &bootstrap.memory, original_crt_table + i * 8u + 4u,
            enabled));
    }
    assert(original_enabled_count == 14u);
    crt_seeded = 0u;
    assert(stronghold_pe32_bootstrap_seed_static_critical_sections(
        &bootstrap, original_crt_table, original_crt_pool, 36u, 8u,
        original_crt_mask, &crt_seeded) ==
        STRONGHOLD_PE32_BOOTSTRAP_OK);
    assert(crt_seeded == 14u);
    uint32_t dense_pool_ordinal = 0u;
    for (uint32_t i = 0u; i < 36u; ++i) {
        assert(stronghold_guest_read32(
            &bootstrap.memory, original_crt_table + i * 8u,
            &crt_pointer));
        if (((original_crt_mask >> i) & UINT64_C(1)) != 0u) {
            assert(crt_pointer ==
                original_crt_pool + dense_pool_ordinal * 24u);
            ++dense_pool_ordinal;
        } else {
            assert(crt_pointer == 0u);
        }
    }
    assert(dense_pool_ordinal == 14u);

    /* A mismatched PE flag bitmap is fail-closed and performs no partial seed. */
    const uint32_t bad_crt_table = TEST_BASE + 0x2280u;
    const uint32_t bad_crt_pool = TEST_BASE + 0x2600u;
    for (uint32_t i = 0u; i < 4u; ++i) {
        assert(stronghold_guest_write32(
            &bootstrap.memory, bad_crt_table + i * 8u, 0u));
        assert(stronghold_guest_write32(
            &bootstrap.memory, bad_crt_table + i * 8u + 4u,
            (uint32_t)((crt_mask >> i) & UINT64_C(1))));
    }
    crt_seeded = 99u;
    assert(stronghold_pe32_bootstrap_seed_static_critical_sections(
        &bootstrap, bad_crt_table, bad_crt_pool, 4u, 8u,
        UINT64_C(0x1), &crt_seeded) ==
        STRONGHOLD_PE32_BOOTSTRAP_INVALID);
    assert(crt_seeded == 0u);
    assert(stronghold_guest_read32(
        &bootstrap.memory, bad_crt_table, &crt_pointer));
    assert(crt_pointer == 0u);

    assert(bootstrap.runtime.tib_stack_limit ==
        STRONGHOLD_PE32_BOOTSTRAP_STACK_BASE);
    assert(bootstrap.runtime.tib_stack_base ==
        STRONGHOLD_PE32_BOOTSTRAP_STACK_BASE +
        STRONGHOLD_PE32_BOOTSTRAP_STACK_SIZE);
    uint32_t guest_stack_base = 0u;
    uint32_t guest_stack_limit = 0u;
    assert(stronghold_guest_read32(
        &bootstrap.memory,
        bootstrap.runtime.tib_guest_va +
            STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_BASE_OFFSET,
        &guest_stack_base));
    assert(stronghold_guest_read32(
        &bootstrap.memory,
        bootstrap.runtime.tib_guest_va +
            STRONGHOLD_WIN32_HLE_RUNTIME_TIB_STACK_LIMIT_OFFSET,
        &guest_stack_limit));
    assert(guest_stack_base == bootstrap.runtime.tib_stack_base);
    assert(guest_stack_limit == bootstrap.runtime.tib_stack_limit);
    assert(bootstrap.cpu.esp >= guest_stack_limit);
    assert(bootstrap.cpu.esp < guest_stack_base);

    const uint32_t entry = stronghold_pe32_bootstrap_entry_point(&bootstrap);
    assert(stronghold_pe32_bootstrap_register_function(
        &bootstrap, entry, entry_loop) ==
        STRONGHOLD_PE32_BOOTSTRAP_OK);

    uint32_t steps_executed = 99u;
    assert(stronghold_pe32_bootstrap_run_steps(
        &bootstrap, 3u, &steps_executed) ==
        STRONGHOLD_PE32_BOOTSTRAP_OK);
    assert(steps_executed == 3u);
    assert(bootstrap.cpu.eax == 3u);
    assert(bootstrap.cpu.eip == entry);
    assert(stronghold_pe32_bootstrap_run_steps(
        &bootstrap, 2u, &steps_executed) ==
        STRONGHOLD_PE32_BOOTSTRAP_OK);
    assert(steps_executed == 2u);
    assert(bootstrap.cpu.eax == 5u);
    assert(bootstrap.cpu.eip == entry);
    assert(stronghold_pe32_bootstrap_run_steps(
        &bootstrap, 0u, &steps_executed) ==
        STRONGHOLD_PE32_BOOTSTRAP_INVALID);
    assert(steps_executed == 0u);

    assert(stronghold_recomp_unbind(
        &bootstrap.runtime.dispatch, entry) ==
        STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(stronghold_pe32_bootstrap_register_function(
        &bootstrap, entry, entry_return) ==
        STRONGHOLD_PE32_BOOTSTRAP_OK);
    const uint32_t return_va = 0x0040F100u;
    assert(stronghold_guest_write32(
        &bootstrap.memory, bootstrap.cpu.esp, return_va));
    assert(stronghold_pe32_bootstrap_run_steps(
        &bootstrap, 2u, &steps_executed) ==
        STRONGHOLD_PE32_BOOTSTRAP_EXECUTION_UNAVAILABLE);
    assert(steps_executed == 1u);
    assert(bootstrap.cpu.exception_code == 0u);
    assert(bootstrap.cpu.eip == return_va);

    free(pe);
    stronghold_pe32_bootstrap_destroy(&bootstrap);
    assert(bootstrap.guest_arena == NULL);
    assert(bootstrap.guest_arena_size == 0u);
    assert(!bootstrap.execution_ready);
    stronghold_pe32_bootstrap_destroy(&bootstrap);
    assert(bootstrap.guest_arena == NULL);
    puts("pe32_bootstrap: PASS");
    return 0;
}
