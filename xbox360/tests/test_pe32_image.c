#include "pe32_image.h"
#include "guest_address_space.h"
#include "win32_imports.h"
#include "pe32_loader.h"
#include "guest_module_registry.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    TEST_FILE_BYTES = 0x600,
    TEST_IMAGE_BYTES = 0x3000,
    TEST_BASE = 0x00400000u,
    TEST_NT_OFFSET = 0x80u,
    TEST_OPTIONAL_OFFSET = 0x98u,
    TEST_SECTION_TABLE_OFFSET = 0x178u
};

static void put_u16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void put_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static uint8_t *make_pe32(size_t *size_out)
{
    uint8_t *file = (uint8_t *)calloc(TEST_FILE_BYTES, 1u);
    assert(file != NULL);
    *size_out = TEST_FILE_BYTES;

    put_u16(file, 0x5A4Du);
    put_u32(file + 0x3Cu, TEST_NT_OFFSET);
    put_u32(file + TEST_NT_OFFSET, 0x00004550u);

    uint8_t *coff = file + TEST_NT_OFFSET + 4u;
    put_u16(coff + 0u, STRONGHOLD_PE32_MACHINE_I386);
    put_u16(coff + 2u, 2u);
    put_u16(coff + 16u, 224u);

    uint8_t *optional = file + TEST_OPTIONAL_OFFSET;
    put_u16(optional + 0u, 0x010Bu);
    put_u32(optional + 16u, 0x1000u);
    put_u32(optional + 20u, 0x1000u);
    put_u32(optional + 24u, 0x2000u);
    put_u32(optional + 28u, TEST_BASE);
    put_u32(optional + 32u, 0x1000u);
    put_u32(optional + 36u, 0x200u);
    put_u32(optional + 56u, TEST_IMAGE_BYTES);
    put_u32(optional + 60u, 0x200u);
    put_u16(optional + 68u, 2u);
    put_u32(optional + 92u, 16u);
    put_u32(optional + 96u, 0x20A0u);
    put_u32(optional + 96u + 4u, 0x60u);
    put_u32(optional + 96u + 8u, 0x2000u);
    put_u32(optional + 96u + 12u, 0x28u);
    put_u32(optional + 96u + 5u * 8u, 0x2080u);
    put_u32(optional + 96u + 5u * 8u + 4u, 12u);

    uint8_t *text = file + TEST_SECTION_TABLE_OFFSET;
    memcpy(text, ".text", 5u);
    put_u32(text + 8u, 0x100u);
    put_u32(text + 12u, 0x1000u);
    put_u32(text + 16u, 0x200u);
    put_u32(text + 20u, 0x200u);
    put_u32(text + 36u, 0x60000020u);
    file[0x200u] = 0xC3u;
    put_u32(file + 0x210u, TEST_BASE + 0x1234u);

    uint8_t *idata = text + 40u;
    memcpy(idata, ".idata", 6u);
    put_u32(idata + 8u, 0x100u);
    put_u32(idata + 12u, 0x2000u);
    put_u32(idata + 16u, 0x200u);
    put_u32(idata + 20u, 0x400u);
    /* The real Stronghold HD IAT resides in read-only .rdata. The loader
     * must still be able to apply import bindings to this mapped section. */
    put_u32(idata + 36u, 0x40000040u);

    /* One IMAGE_IMPORT_DESCRIPTOR and a zero terminator. */
    put_u32(file + 0x400u, 0x2040u);
    put_u32(file + 0x40Cu, 0x2030u);
    put_u32(file + 0x410u, 0x2060u);
    memcpy(file + 0x430u, "KERNEL32.dll", 13u);
    put_u32(file + 0x440u, 0x2070u);
    put_u32(file + 0x444u, 0x80000007u);
    put_u32(file + 0x448u, 0u);
    put_u32(file + 0x460u, 0x2070u);
    put_u32(file + 0x464u, 0x80000007u);
    put_u16(file + 0x470u, 2u);
    memcpy(file + 0x472u, "GetTickCount", 13u);
    put_u32(file + 0x480u, 0x1000u);
    put_u32(file + 0x484u, 12u);
    put_u16(file + 0x488u, 0x3010u);
    put_u16(file + 0x48Au, 0u);

    /* A one-symbol export directory with ordinal base 7. */
    put_u32(file + 0x4ACu, 0x20E0u); /* DLL name RVA */
    put_u32(file + 0x4B0u, 7u);      /* Ordinal base */
    put_u32(file + 0x4B4u, 1u);      /* NumberOfFunctions */
    put_u32(file + 0x4B8u, 1u);      /* NumberOfNames */
    put_u32(file + 0x4BCu, 0x20C8u); /* AddressOfFunctions */
    put_u32(file + 0x4C0u, 0x20CCu); /* AddressOfNames */
    put_u32(file + 0x4C4u, 0x20D0u); /* AddressOfNameOrdinals */
    put_u32(file + 0x4C8u, 0x1000u); /* Function RVA */
    put_u32(file + 0x4CCu, 0x20D2u); /* Export name RVA */
    put_u16(file + 0x4D0u, 0u);      /* Function index */
    memcpy(file + 0x4D2u, "FixtureExport", 14u);
    memcpy(file + 0x4E0u, "fixture.dll", 12u);
    memcpy(file + 0x4F0u, "OtherDLL.Symbol", 16u); /* Forwarder test */

    return file;
}

static void test_valid_image_and_imports(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image(file, file_size, &memory, &image));
    assert(image.machine == STRONGHOLD_PE32_MACHINE_I386);
    assert(image.section_count == 2u);
    assert(image.image_base == TEST_BASE);
    assert(image.entry_point_va == TEST_BASE + 0x1000u);
    assert(image.import_directory_rva == 0x2000u);
    assert(image.export_directory_rva == 0x20A0u);
    assert(image.export_directory_size == 0x60u);
    assert(image.sections[0].mapped_size == 0x200u);
    assert(image.sections[1].virtual_address == 0x2000u);
    assert(image.import_directory_size == 0x28u);
    assert(arena[0x1000u] == 0xC3u);
    assert(arena[0x1010u] == 0x34u && arena[0x1011u] == 0x12u);

    uint32_t probe32 = 0u;
    uint16_t probe16 = 0u;
    uint8_t probe8 = 0u;
    assert(stronghold_guest_read32(&memory, TEST_BASE + 0x2000u, &probe32) &&
           probe32 == 0x2040u);
    assert(stronghold_guest_read32(&memory, TEST_BASE + 0x200Cu, &probe32) &&
           probe32 == 0x2030u);
    assert(stronghold_guest_read32(&memory, TEST_BASE + 0x2010u, &probe32) &&
           probe32 == 0x2060u);
    assert(stronghold_guest_read8(&memory, TEST_BASE + 0x2030u, &probe8) &&
           probe8 == 'K');
    assert(stronghold_guest_read32(&memory, TEST_BASE + 0x2040u, &probe32) &&
           probe32 == 0x2070u);
    assert(stronghold_guest_read32(&memory, TEST_BASE + 0x2044u, &probe32) &&
           probe32 == 0x80000007u);
    assert(stronghold_guest_read16(&memory, TEST_BASE + 0x2070u, &probe16) &&
           probe16 == 2u);
    assert(stronghold_guest_read8(&memory, TEST_BASE + 0x2072u, &probe8) &&
           probe8 == 'G');

    size_t required = 0u;
    assert(stronghold_pe32_collect_imports(
        &memory, &image, NULL, 0u, &required));
    assert(required == 2u);

    StrongholdPe32Import imports[2] = { 0 };
    size_t written = 0u;
    assert(stronghold_pe32_collect_imports(
        &memory, &image, imports, 2u, &written));
    assert(written == 2u);
    assert(strcmp(imports[0].module, "KERNEL32.dll") == 0);
    assert(strcmp(imports[0].name, "GetTickCount") == 0);
    assert(!imports[0].by_ordinal && imports[0].iat_guest_va == TEST_BASE + 0x2060u);
    assert(strcmp(imports[1].module, "KERNEL32.dll") == 0);
    assert(imports[1].by_ordinal && imports[1].ordinal == 7u);
    assert(imports[1].iat_guest_va == TEST_BASE + 0x2064u);

    /* End-to-end PE import inventory -> explicit Win32 stub binding -> IAT. */
    StrongholdWin32ImportBinding binding_storage[2] = { 0 };
    StrongholdWin32ImportTable binding_table = { 0 };
    assert(stronghold_win32_import_table_init(
        &binding_table, binding_storage, 2u));
    assert(stronghold_win32_import_bind_name(
        &binding_table, "KERNEL32.dll", "GetTickCount",
        TEST_BASE + 0x1100u) == STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_win32_import_bind_ordinal(
        &binding_table, "KERNEL32.dll", 7u,
        TEST_BASE + 0x1120u) == STRONGHOLD_WIN32_IMPORT_OK);
    size_t unresolved_index = SIZE_MAX;
    assert(stronghold_win32_bind_pe_imports(
        &memory, imports, written, &binding_table, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved_index == SIZE_MAX);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2060u, &probe32));
    assert(probe32 == TEST_BASE + 0x1100u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2064u, &probe32));
    assert(probe32 == TEST_BASE + 0x1120u);

    /* The loader orchestration repeats collection internally and owns its
     * bounded temporary import array; unresolved symbols leave the IAT intact. */
    assert(stronghold_guest_write32(
        &memory, TEST_BASE + 0x2060u, 0x2070u));
    assert(stronghold_guest_write32(
        &memory, TEST_BASE + 0x2064u, 0x80000007u));
    StrongholdWin32ImportTable partial_table = binding_table;
    partial_table.count = 1u;
    assert(stronghold_pe32_bind_image_imports(
        &memory, &image, &partial_table, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_UNRESOLVED);
    assert(unresolved_index == 1u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2060u, &probe32));
    assert(probe32 == 0x2070u);
    assert(stronghold_pe32_bind_image_imports(
        &memory, &image, &binding_table, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved_index == SIZE_MAX);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2060u, &probe32));
    assert(probe32 == TEST_BASE + 0x1100u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2064u, &probe32));
    assert(probe32 == TEST_BASE + 0x1120u);

    imports[1].ordinal = 8u;
    assert(stronghold_win32_bind_pe_imports(
        &memory, imports, written, &binding_table, &unresolved_index) ==
        STRONGHOLD_WIN32_IMPORT_UNRESOLVED);
    assert(unresolved_index == 1u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2060u, &probe32));
    assert(probe32 == TEST_BASE + 0x1100u);

    StrongholdPe32Import too_small[1];
    memset(too_small, 0xA5, sizeof(too_small));
    assert(!stronghold_pe32_collect_imports(
        &memory, &image, too_small, 1u, &required));
    assert(required == 2u);
    assert((uint8_t)too_small[0].module[0] == 0xA5u);

    free(arena);
    free(file);
}



static void test_export_lookup_by_name_and_ordinal(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image(file, file_size, &memory, &image));

    uint32_t guest_va = UINT32_MAX;
    assert(stronghold_pe32_find_export_by_name(
        &memory, &image, "FixtureExport", &guest_va) ==
        STRONGHOLD_PE32_EXPORT_FOUND);
    assert(guest_va == TEST_BASE + 0x1000u);
    assert(stronghold_pe32_find_export_by_ordinal(
        &memory, &image, 7u, &guest_va) ==
        STRONGHOLD_PE32_EXPORT_FOUND);
    assert(guest_va == TEST_BASE + 0x1000u);

    guest_va = UINT32_MAX;
    assert(stronghold_pe32_find_export_by_name(
        &memory, &image, "fixtureexport", &guest_va) ==
        STRONGHOLD_PE32_EXPORT_NOT_FOUND);
    assert(guest_va == 0u);
    assert(stronghold_pe32_find_export_by_name(
        &memory, &image, "MissingExport", &guest_va) ==
        STRONGHOLD_PE32_EXPORT_NOT_FOUND);
    assert(stronghold_pe32_find_export_by_ordinal(
        &memory, &image, 6u, &guest_va) ==
        STRONGHOLD_PE32_EXPORT_NOT_FOUND);
    assert(stronghold_pe32_find_export_by_ordinal(
        &memory, &image, 8u, &guest_va) ==
        STRONGHOLD_PE32_EXPORT_NOT_FOUND);

    free(arena);
    free(file);
}

static void test_export_forwarders_and_malformed_tables_fail_closed(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);
    /* A function RVA inside the export directory denotes a forwarder string. */
    put_u32(file + 0x4C8u, 0x20F0u);
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image(file, file_size, &memory, &image));
    uint32_t guest_va = UINT32_MAX;
    assert(stronghold_pe32_find_export_by_name(
        &memory, &image, "FixtureExport", &guest_va) ==
        STRONGHOLD_PE32_EXPORT_FORWARDED);
    assert(guest_va == 0u);
    free(arena);
    free(file);

    file = make_pe32(&file_size);
    arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);
    /* A name ordinal index outside NumberOfFunctions is malformed. */
    put_u16(file + 0x4D0u, 1u);
    memory = (StrongholdGuestMemory){ 0 };
    image = (StrongholdPe32Image){ 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image(file, file_size, &memory, &image));
    assert(stronghold_pe32_find_export_by_name(
        &memory, &image, "FixtureExport", &guest_va) ==
        STRONGHOLD_PE32_EXPORT_INVALID);
    assert(guest_va == 0u);
    free(arena);
    free(file);

    file = make_pe32(&file_size);
    arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);
    /* Name count cannot exceed function count. */
    put_u32(file + 0x4B8u, 2u);
    memory = (StrongholdGuestMemory){ 0 };
    image = (StrongholdPe32Image){ 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image(file, file_size, &memory, &image));
    assert(stronghold_pe32_find_export_by_ordinal(
        &memory, &image, 7u, &guest_va) ==
        STRONGHOLD_PE32_EXPORT_INVALID);
    free(arena);
    free(file);
}

static void test_staged_load_maps_then_binds_imports(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    /* The PE image must map at 0x00400000 inside the shared 0..64 MiB
     * arena; the arena itself is not based at the PE ImageBase. */
    const size_t arena_size = (size_t)TEST_BASE + TEST_IMAGE_BYTES + 0x1000u;
    uint8_t *arena = (uint8_t *)calloc(arena_size, 1u);
    assert(arena != NULL);

    StrongholdGuestMemory memory = { 0 };
    StrongholdGuestAddressSpace address_space;
    StrongholdPe32Image image = { 0 };
    stronghold_guest_address_space_init(&address_space);
    assert(stronghold_guest_memory_init(&memory, arena, 0u, arena_size));
    assert(stronghold_guest_memory_contains(
        &memory, TEST_BASE, TEST_IMAGE_BYTES));
    assert(!stronghold_guest_memory_contains(
        &memory, (uint32_t)arena_size, 1u));

    StrongholdWin32ImportBinding storage[2] = { 0 };
    StrongholdWin32ImportTable bindings = { 0 };
    assert(stronghold_win32_import_table_init(&bindings, storage, 2u));
    assert(stronghold_win32_import_bind_name(
        &bindings, "KERNEL32.dll", "GetTickCount",
        TEST_BASE + 0x1100u) == STRONGHOLD_WIN32_IMPORT_OK);

    size_t unresolved = SIZE_MAX;
    assert(stronghold_pe32_load_image(
        file, file_size, &memory, &address_space, &bindings,
        &image, &unresolved) == STRONGHOLD_PE32_LOAD_IMPORTS_FAILED);
    assert(unresolved == 1u);
    assert(address_space.count == 1u);
    assert(image.entry_point_va == TEST_BASE + 0x1000u);

    uint32_t value = 0u;
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2060u, &value));
    assert(value == 0x2070u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2064u, &value));
    assert(value == 0x80000007u);

    /* Add the missing ordinal export and resume binding without remapping. */
    assert(stronghold_win32_import_bind_ordinal(
        &bindings, "KERNEL32.dll", 7u,
        TEST_BASE + 0x1120u) == STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_pe32_bind_image_imports(
        &memory, &image, &bindings, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved == SIZE_MAX);
    assert(address_space.count == 1u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2064u, &value));
    assert(value == TEST_BASE + 0x1120u);

    free(arena);
    free(file);
}

static void test_empty_import_directory_and_invalid_binding_table(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);

    /* A PE with no import directory needs no binding storage. */
    put_u32(file + TEST_OPTIONAL_OFFSET + 96u + 8u, 0u);
    put_u32(file + TEST_OPTIONAL_OFFSET + 96u + 12u, 0u);
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image(file, file_size, &memory, &image));

    StrongholdWin32ImportTable empty_table = { 0 };
    assert(stronghold_win32_import_table_init(&empty_table, NULL, 0u));
    size_t unresolved = 0u;
    assert(stronghold_pe32_bind_image_imports(
        &memory, &image, &empty_table, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved == SIZE_MAX);

    /* Even the zero-import fast path rejects corrupted table metadata. */
    empty_table.count = 1u;
    assert(stronghold_pe32_bind_image_imports(
        &memory, &image, &empty_table, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_INVALID);
    assert(unresolved == SIZE_MAX);

    free(arena);
    free(file);
}

static void test_rejects_unaligned_import_thunk_tables(void)
{
    /* OriginalFirstThunk and FirstThunk are arrays of 32-bit entries.
     * Their RVAs must be DWORD-aligned even though x86 permits unaligned reads. */
    const uint32_t malformed_rvas[2] = { 0x2041u, 0x2061u };
    const size_t descriptor_offsets[2] = { 0x400u, 0x410u };
    for (size_t case_index = 0u; case_index < 2u; ++case_index) {
        size_t file_size = 0u;
        uint8_t *file = make_pe32(&file_size);
        uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
        assert(arena != NULL);
        put_u32(file + descriptor_offsets[case_index],
                malformed_rvas[case_index]);

        StrongholdGuestMemory memory = { 0 };
        StrongholdPe32Image image = { 0 };
        assert(stronghold_guest_memory_init(
            &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
        assert(stronghold_pe32_map_image(file, file_size, &memory, &image));

        StrongholdPe32Import imports[2] = { 0 };
        size_t import_count = 0u;
        assert(!stronghold_pe32_collect_imports(
            &memory, &image, imports, 2u, &import_count));

        free(arena);
        free(file);
    }
}


static void test_rejects_iat_slots_in_unmapped_image_gaps(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image(file, file_size, &memory, &image));

    /* The RVA is inside SizeOfImage but falls in the unmapped section gap. */
    assert(stronghold_guest_write32(&memory, TEST_BASE + 0x2010u, 0x1800u));
    StrongholdPe32Import imports[2] = { 0 };
    size_t count = 0u;
    assert(!stronghold_pe32_collect_imports(
        &memory, &image, imports, 2u, &count));
    assert(count == 0u);

    free(arena);
    free(file);
}

static void test_highlow_relocation_at_nonpreferred_base(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);
    const uint32_t load_base = TEST_BASE + 0x00100000u;
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, load_base, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image_at(
        file, file_size, &memory, load_base, &image));
    assert(image.preferred_image_base == TEST_BASE);
    assert(image.image_base == load_base);
    assert(image.entry_point_va == load_base + 0x1000u);
    uint32_t relocated = 0u;
    assert(stronghold_guest_read32(&memory, load_base + 0x1010u, &relocated));
    assert(relocated == load_base + 0x1234u);
    free(arena);
    free(file);
}

static void test_highlow_relocation_at_xenon_base_preserves_guest_little_endian(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);

    const uint32_t load_base = 0x82000000u;
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, load_base, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image_at(
        file, file_size, &memory, load_base, &image));

    assert(image.preferred_image_base == TEST_BASE);
    assert(image.image_base == load_base);
    assert(image.entry_point_va == load_base + 0x1000u);

    /* HIGHLOW arithmetic is modulo 2^32; guest PE data stays x86 little-endian. */
    uint32_t relocated = 0u;
    assert(stronghold_guest_read32(
        &memory, load_base + 0x1010u, &relocated));
    assert(relocated == 0x82001234u);
    assert(arena[0x1010u] == 0x34u);
    assert(arena[0x1011u] == 0x12u);
    assert(arena[0x1012u] == 0x00u);
    assert(arena[0x1013u] == 0x82u);

    free(arena);
    free(file);
}

static void test_rejects_unsupported_relocation_atomically(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)malloc(TEST_IMAGE_BYTES);
    assert(arena != NULL);
    memset(arena, 0xA5, TEST_IMAGE_BYTES);
    put_u16(file + 0x488u, 0x2010u); /* HIGH, unsupported by this loader. */
    const uint32_t load_base = TEST_BASE + 0x00100000u;
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, load_base, TEST_IMAGE_BYTES));
    assert(!stronghold_pe32_map_image_at(
        file, file_size, &memory, load_base, &image));
    for (size_t i = 0u; i < TEST_IMAGE_BYTES; ++i)
        assert(arena[i] == 0xA5u);
    free(arena);
    free(file);
}

static void assert_relocation_target_overlap_rejected(uint16_t second_entry)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)malloc(TEST_IMAGE_BYTES);
    assert(arena != NULL);
    memset(arena, 0xA5, TEST_IMAGE_BYTES);

    /* The fixture's first HIGHLOW entry targets RVA 0x1010. The second
     * entry either duplicates it or starts two bytes into that dword. */
    put_u16(file + 0x48Au, second_entry);
    const uint32_t load_base = TEST_BASE + 0x00100000u;
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, load_base, TEST_IMAGE_BYTES));
    assert(!stronghold_pe32_map_image_at(
        file, file_size, &memory, load_base, &image));
    for (size_t i = 0u; i < TEST_IMAGE_BYTES; ++i)
        assert(arena[i] == 0xA5u);

    free(arena);
    free(file);
}

static void test_rejects_duplicate_and_overlapping_relocation_targets_atomically(void)
{
    assert_relocation_target_overlap_rejected(0x3010u);
    assert_relocation_target_overlap_rejected(0x3012u);
}

static void assert_bad_relocation_block_rejected_atomically(
    uint32_t page_rva, uint32_t block_size, uint16_t entry)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)malloc(TEST_IMAGE_BYTES);
    assert(arena != NULL);
    memset(arena, 0xA5, TEST_IMAGE_BYTES);

    put_u32(file + 0x480u, page_rva);
    put_u32(file + 0x484u, block_size);
    put_u16(file + 0x488u, entry);

    const uint32_t load_base = TEST_BASE + 0x00100000u;
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, load_base, TEST_IMAGE_BYTES));
    assert(!stronghold_pe32_map_image_at(
        file, file_size, &memory, load_base, &image));
    for (size_t i = 0u; i < TEST_IMAGE_BYTES; ++i)
        assert(arena[i] == 0xA5u);

    free(arena);
    free(file);
}

static void test_rejects_malformed_relocation_blocks_atomically(void)
{
    /* Invalid block lengths: undersized, odd, oversized, and truncated tail. */
    assert_bad_relocation_block_rejected_atomically(0x1000u, 6u, 0x3010u);
    assert_bad_relocation_block_rejected_atomically(0x1000u, 9u, 0x3010u);
    assert_bad_relocation_block_rejected_atomically(0x1000u, 14u, 0x3010u);
    assert_bad_relocation_block_rejected_atomically(0x1000u, 8u, 0x3010u);

    /* Page RVA must be aligned and inside the image. */
    assert_bad_relocation_block_rejected_atomically(0x1001u, 12u, 0x3010u);
    assert_bad_relocation_block_rejected_atomically(0x3000u, 12u, 0x3010u);

    /* HIGHLOW target must fit wholly inside one mapped image section. */
    assert_bad_relocation_block_rejected_atomically(0x1000u, 12u, 0x3800u);
    assert_bad_relocation_block_rejected_atomically(0x2000u, 12u, 0x3FFEu);
}


static void test_rejects_bad_headers_without_touching_arena(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)malloc(TEST_IMAGE_BYTES);
    assert(arena != NULL);
    memset(arena, 0xA5, TEST_IMAGE_BYTES);
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));

    put_u16(file + TEST_NT_OFFSET + 4u, 0x8664u);
    assert(!stronghold_pe32_map_image(file, file_size, &memory, &image));
    assert(arena[0] == 0xA5u);

    put_u16(file + TEST_NT_OFFSET + 4u, STRONGHOLD_PE32_MACHINE_I386);
    put_u32(file + TEST_SECTION_TABLE_OFFSET + 20u, 0x5F0u);
    assert(!stronghold_pe32_map_image(file, file_size, &memory, &image));
    assert(arena[0] == 0xA5u);

    free(arena);
    free(file);
}

static void test_accepts_unaligned_raw_section_size(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);
    /* Raw offsets obey FileAlignment; raw byte lengths need not be rounded. */
    put_u32(file + TEST_SECTION_TABLE_OFFSET + 16u, 0x1FFu);
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image(file, file_size, &memory, &image));
    assert(image.sections[0].raw_size == 0x1FFu);
    free(arena);
    free(file);
}

static void test_rejects_image_outside_guest_arena(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE + 0x10000u, TEST_IMAGE_BYTES));
    assert(!stronghold_pe32_map_image(file, file_size, &memory, &image));
    free(arena);
    free(file);
}


static void test_fixed_base_image_without_relocations(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);

    /* Match the real Stronghold HD loader constraint: stripped relocations. */
    put_u16(file + TEST_NT_OFFSET + 4u + 18u, 0x0103u);
    put_u32(file + TEST_OPTIONAL_OFFSET + 96u + 5u * 8u, 0u);
    put_u32(file + TEST_OPTIONAL_OFFSET + 96u + 5u * 8u + 4u, 0u);

    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));
    assert(stronghold_pe32_map_image(file, file_size, &memory, &image));
    assert(image.preferred_image_base == TEST_BASE);
    assert(image.image_base == TEST_BASE);
    assert(image.base_relocation_rva == 0u);
    assert(image.base_relocation_size == 0u);
    assert(arena[0x1000u] == 0xC3u);

    free(arena);
    free(file);
}

static void test_stripped_relocations_reject_nonpreferred_base_atomically(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)malloc(TEST_IMAGE_BYTES);
    assert(arena != NULL);
    memset(arena, 0xA5, TEST_IMAGE_BYTES);

    put_u16(file + TEST_NT_OFFSET + 4u + 18u, 0x0103u);
    put_u32(file + TEST_OPTIONAL_OFFSET + 96u + 5u * 8u, 0u);
    put_u32(file + TEST_OPTIONAL_OFFSET + 96u + 5u * 8u + 4u, 0u);

    const uint32_t load_base = TEST_BASE + 0x00100000u;
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image image = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, load_base, TEST_IMAGE_BYTES));
    assert(!stronghold_pe32_map_image_at(
        file, file_size, &memory, load_base, &image));
    for (size_t i = 0u; i < TEST_IMAGE_BYTES; ++i)
        assert(arena[i] == 0xA5u);

    free(arena);
    free(file);
}


static void test_preflight_image_range_before_reservation(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint32_t base = 0u;
    uint32_t image_size = 0u;
    assert(stronghold_pe32_get_image_range(
        file, file_size, &base, &image_size));
    assert(base == TEST_BASE);
    assert(image_size == TEST_IMAGE_BYTES);

    /* A caller can reserve this exact range before mapping touches guest RAM. */
    StrongholdGuestAddressSpace address_space;
    stronghold_guest_address_space_init(&address_space);
    assert(stronghold_guest_address_space_reserve(
        &address_space, base, image_size, STRONGHOLD_GUEST_REGION_HD_IMAGE));
    assert(stronghold_guest_address_space_overlaps(
        &address_space, base, image_size));
    assert(!stronghold_guest_address_space_reserve(
        &address_space, base + 0x1000u, 0x1000u,
        STRONGHOLD_GUEST_REGION_STACK));

    put_u16(file + TEST_NT_OFFSET + 4u, 0x8664u);
    assert(!stronghold_pe32_get_image_range(
        file, file_size, &base, &image_size));
    free(file);
}


static void test_reserved_map_success_and_collision_rejection(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(TEST_IMAGE_BYTES, 1u);
    assert(arena != NULL);

    StrongholdGuestMemory memory = { 0 };
    StrongholdGuestAddressSpace address_space;
    StrongholdPe32Image image = { 0 };
    stronghold_guest_address_space_init(&address_space);
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));

    assert(stronghold_pe32_map_image_reserved(
        file, file_size, &memory, &address_space, &image));
    assert(address_space.count == 1u);
    assert(address_space.regions[0].start == TEST_BASE);
    assert(address_space.regions[0].end_exclusive ==
           (uint64_t)TEST_BASE + TEST_IMAGE_BYTES);
    assert(address_space.regions[0].kind ==
           STRONGHOLD_GUEST_REGION_HD_IMAGE);
    assert(arena[0x1000u] == 0xC3u);

    /* A second reservation of the same PE range is rejected before mapping. */
    arena[0x1000u] = 0x5Au;
    StrongholdPe32Image second_image = { 0 };
    assert(!stronghold_pe32_map_image_reserved(
        file, file_size, &memory, &address_space, &second_image));
    assert(address_space.count == 1u);
    assert(arena[0x1000u] == 0x5Au);

    free(arena);
    free(file);
}

static void test_reserved_map_rolls_back_after_mapper_rejection(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)malloc(TEST_IMAGE_BYTES);
    assert(arena != NULL);
    memset(arena, 0xA5, TEST_IMAGE_BYTES);

    /* Preflight accepts the PE headers, but the full mapper rejects the
     * out-of-file .text raw range after the guest VA reservation is made. */
    put_u32(file + TEST_SECTION_TABLE_OFFSET + 20u, 0x5F0u);

    StrongholdGuestMemory memory = { 0 };
    StrongholdGuestAddressSpace address_space;
    StrongholdPe32Image image = { 0 };
    stronghold_guest_address_space_init(&address_space);
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, TEST_IMAGE_BYTES));

    assert(!stronghold_pe32_map_image_reserved(
        file, file_size, &memory, &address_space, &image));
    assert(address_space.count == 0u);
    for (size_t i = 0u; i < TEST_IMAGE_BYTES; ++i)
        assert(arena[i] == 0xA5u);

    free(arena);
    free(file);
}


static void test_guest_module_registry_resolves_exports_and_fails_closed(void)
{
    size_t file_size = 0u;
    uint8_t *file = make_pe32(&file_size);
    uint8_t *arena = (uint8_t *)calloc(0x8000u, 1u);
    assert(arena != NULL);
    StrongholdGuestMemory memory = { 0 };
    StrongholdPe32Image importer = { 0 };
    StrongholdPe32Image dependency = { 0 };
    assert(stronghold_guest_memory_init(
        &memory, arena, TEST_BASE, 0x8000u));
    assert(stronghold_pe32_map_image(
        file, file_size, &memory, &importer));
    assert(stronghold_pe32_map_image_at(
        file, file_size, &memory, TEST_BASE + 0x4000u, &dependency));

    const char module_name[] = "fixture.dll";
    const char export_name[] = "FixtureExport";
    assert(stronghold_guest_write_bytes(
        &memory, TEST_BASE + 0x2030u, module_name, sizeof(module_name)));
    assert(stronghold_guest_write_bytes(
        &memory, TEST_BASE + 0x2072u, export_name, sizeof(export_name)));

    StrongholdGuestModule storage[1] = { 0 };
    StrongholdGuestModuleRegistry registry = { 0 };
    assert(stronghold_guest_module_registry_init(&registry, storage, 1u));
    assert(stronghold_guest_module_register(
        &registry, "plugins/Fixture.DLL", &dependency) ==
        STRONGHOLD_GUEST_MODULE_OK);
    assert(stronghold_guest_module_register(
        &registry, "FIXTURE.dll", &dependency) ==
        STRONGHOLD_GUEST_MODULE_DUPLICATE);
    assert(stronghold_guest_module_find(
        &registry, "fixture.DLL") == &storage[0].image);

    size_t unresolved = SIZE_MAX;
    assert(stronghold_guest_module_bind_imports(
        &memory, &importer, &registry, NULL, &unresolved) ==
        STRONGHOLD_GUEST_MODULE_OK);
    assert(unresolved == SIZE_MAX);
    uint32_t value = 0u;
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2060u, &value));
    assert(value == dependency.image_base + 0x1000u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2064u, &value));
    assert(value == dependency.image_base + 0x1000u);

    /* A loaded module with a missing export must not silently fall back to HLE. */
    assert(stronghold_guest_write32(
        &memory, TEST_BASE + 0x2060u, 0x2070u));
    assert(stronghold_guest_write32(
        &memory, TEST_BASE + 0x2064u, 0x80000007u));
    const char missing_name[] = "MissingExport";
    assert(stronghold_guest_write_bytes(
        &memory, TEST_BASE + 0x2072u, missing_name, sizeof(missing_name)));
    assert(stronghold_guest_module_bind_imports(
        &memory, &importer, &registry, NULL, &unresolved) ==
        STRONGHOLD_GUEST_MODULE_EXPORT_NOT_FOUND);
    assert(unresolved == 0u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2060u, &value) && value == 0x2070u);

    /* Forwarded exports are reported, never treated as callable guest VAs. */
    assert(stronghold_guest_write32(
        &memory, dependency.image_base + 0x20C8u, 0x20F0u));
    assert(stronghold_guest_write_bytes(
        &memory, TEST_BASE + 0x2072u, export_name, sizeof(export_name)));
    assert(stronghold_guest_module_bind_imports(
        &memory, &importer, &registry, NULL, &unresolved) ==
        STRONGHOLD_GUEST_MODULE_FORWARDER_UNSUPPORTED);
    assert(unresolved == 0u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2060u, &value) && value == 0x2070u);

    /* Unregistered Win32 modules continue through the existing HLE table. */
    assert(stronghold_guest_write_bytes(
        &memory, TEST_BASE + 0x2030u, "KERNEL32.dll", 13u));
    assert(stronghold_guest_write_bytes(
        &memory, TEST_BASE + 0x2072u, "GetTickCount", 13u));
    StrongholdWin32ImportBinding hle_storage[2] = { 0 };
    StrongholdWin32ImportTable hle = { 0 };
    assert(stronghold_win32_import_table_init(&hle, hle_storage, 2u));
    assert(stronghold_win32_import_bind_name(
        &hle, "KERNEL32.dll", "GetTickCount",
        TEST_BASE + 0x1100u) == STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_win32_import_bind_ordinal(
        &hle, "KERNEL32.dll", 7u,
        TEST_BASE + 0x1120u) == STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_guest_module_bind_imports(
        &memory, &importer, &registry, &hle, &unresolved) ==
        STRONGHOLD_GUEST_MODULE_OK);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2060u, &value) && value == TEST_BASE + 0x1100u);
    assert(stronghold_guest_read32(
        &memory, TEST_BASE + 0x2064u, &value) && value == TEST_BASE + 0x1120u);

    free(arena);
    free(file);
}

int main(void)
{
    test_valid_image_and_imports();
    test_guest_module_registry_resolves_exports_and_fails_closed();
    test_export_lookup_by_name_and_ordinal();
    test_export_forwarders_and_malformed_tables_fail_closed();
    test_staged_load_maps_then_binds_imports();
    test_empty_import_directory_and_invalid_binding_table();
    test_rejects_unaligned_import_thunk_tables();
    test_rejects_iat_slots_in_unmapped_image_gaps();
    test_highlow_relocation_at_nonpreferred_base();
    test_highlow_relocation_at_xenon_base_preserves_guest_little_endian();
    test_rejects_unsupported_relocation_atomically();
    test_rejects_duplicate_and_overlapping_relocation_targets_atomically();
    test_rejects_malformed_relocation_blocks_atomically();
    test_rejects_bad_headers_without_touching_arena();
    test_accepts_unaligned_raw_section_size();
    test_rejects_image_outside_guest_arena();
    test_fixed_base_image_without_relocations();
    test_stripped_relocations_reject_nonpreferred_base_atomically();
    test_preflight_image_range_before_reservation();
    test_reserved_map_success_and_collision_rejection();
    test_reserved_map_rolls_back_after_mapper_rejection();
    puts("PASS: bounded PE32/i386 mapping, import inventory and export lookup");
    return 0;
}
