#include "win32_imports.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t arena[64] = { 0 };
    StrongholdGuestMemory memory;
    StrongholdWin32ImportBinding storage[4];
    StrongholdWin32ImportTable table;
    StrongholdPe32Import imports[3] = { 0 };
    StrongholdPe32Import missing[2] = { 0 };
    size_t missing_count = 0u;
    size_t unresolved = 99u;
    uint32_t value = 0u;

    assert(stronghold_guest_memory_init(&memory, arena, 0x00400000u,
                                        sizeof(arena)));
    assert(stronghold_win32_import_table_init(&table, storage, 4u));
    assert(stronghold_win32_import_bind_name(
        &table, "KERNEL32.dll", "InvalidNullStub", 0u) ==
        STRONGHOLD_WIN32_IMPORT_INVALID);
    assert(stronghold_win32_import_bind_ordinal(
        &table, "KERNEL32.dll", 9u, 0u) ==
        STRONGHOLD_WIN32_IMPORT_INVALID);
    assert(table.count == 0u);
    assert(stronghold_win32_import_bind_name(
        &table, "KERNEL32.dll", "CreateFileA", 0x00400020u) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_win32_import_bind_ordinal(
        &table, "USER32.dll", 17u, 0x00400024u) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_win32_import_bind_name(
        &table, "kernel32.DLL", "CreateFileA", 0x00400028u) ==
        STRONGHOLD_WIN32_IMPORT_DUPLICATE);
    assert(stronghold_win32_import_bind_name(
        &table, "KERNEL32.dll", "ReadFile", 0x0040002Cu) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(stronghold_win32_import_bind_name(
        &table, "KERNEL32.dll", "createfilea", 0x00400028u) ==
        STRONGHOLD_WIN32_IMPORT_OK);

    strcpy(imports[0].module, "C:\\Windows\\System32\\kernel32.DLL");
    strcpy(imports[0].name, "CreateFileA");
    imports[0].iat_guest_va = 0x00400004u;
    StrongholdPe32Import case_probe = imports[0];
    uint32_t resolved_stub = 0u;
    strcpy(case_probe.name, "createfilea");
    assert(stronghold_win32_import_resolve(&table, &case_probe,
                                           &resolved_stub));
    assert(resolved_stub == 0x00400028u);
    strcpy(imports[1].module, "user32.dll");
    imports[1].by_ordinal = true;
    imports[1].ordinal = 17u;
    imports[1].iat_guest_va = 0x00400008u;
    strcpy(imports[2].module, "WINMM.dll");
    strcpy(imports[2].name, "timeGetTime");
    imports[2].iat_guest_va = 0x0040000Cu;

    /* Audit is read-only and returns every unresolved descriptor, not just
     * the first index encountered by the transactional binder. */
    strcpy(imports[1].module, "user32.dll");
    imports[1].ordinal = 18u;
    assert(stronghold_win32_audit_pe_imports(
        imports, 3u, &table, missing, 2u, &missing_count) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(missing_count == 2u);
    assert(missing[0].by_ordinal && missing[0].ordinal == 18u);
    assert(!missing[1].by_ordinal);
    assert(strcmp(missing[1].module, "WINMM.dll") == 0);
    assert(strcmp(missing[1].name, "timeGetTime") == 0);
    assert(stronghold_win32_audit_pe_imports(
        imports, 3u, &table, NULL, 0u, &missing_count) ==
        STRONGHOLD_WIN32_IMPORT_FULL);
    assert(missing_count == 2u);

    imports[1].ordinal = 17u;
    assert(stronghold_win32_bind_pe_imports(
        &memory, imports, 2u, &table, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_OK);
    assert(unresolved == SIZE_MAX);
    assert(stronghold_guest_read32(&memory, 0x00400004u, &value));
    assert(value == 0x00400020u);
    assert(stronghold_guest_read32(&memory, 0x00400008u, &value));
    assert(value == 0x00400024u);

    strcpy(imports[1].module, "user32.dll");
    imports[1].ordinal = 18u;
    assert(stronghold_win32_bind_pe_imports(
        &memory, imports, 2u, &table, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_UNRESOLVED);
    assert(unresolved == 1u);
    /* First IAT slot remains unchanged: unresolved imports are transactional. */
    assert(stronghold_guest_read32(&memory, 0x00400004u, &value));
    assert(value == 0x00400020u);

    imports[1].ordinal = 17u;
    imports[1].iat_guest_va = 0x00400004u;
    assert(stronghold_win32_bind_pe_imports(
        &memory, imports, 2u, &table, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_INVALID);

    /* Distinct but partially overlapping 4-byte IAT slots are also invalid. */
    imports[1].iat_guest_va = 0x00400007u;
    assert(stronghold_win32_bind_pe_imports(
        &memory, imports, 2u, &table, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_INVALID);
    assert(stronghold_guest_read32(&memory, 0x00400004u, &value));
    assert(value == 0x00400020u);

    /* A non-overlapping but unaligned IAT dword is invalid as well. */
    imports[1].iat_guest_va = 0x0040000Du;
    assert(stronghold_win32_bind_pe_imports(
        &memory, imports, 2u, &table, &unresolved) ==
        STRONGHOLD_WIN32_IMPORT_INVALID);
    assert(stronghold_guest_read32(&memory, 0x00400004u, &value));
    assert(value == 0x00400020u);

    assert(!stronghold_win32_import_table_init(NULL, storage, 3u));
    assert(!stronghold_win32_import_resolve(NULL, imports, &value));

    puts("win32_imports: PASS");
    return 0;
}
