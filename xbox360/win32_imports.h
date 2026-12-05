#ifndef STRONGHOLD_WIN32_IMPORTS_H
#define STRONGHOLD_WIN32_IMPORTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "guest_memory.h"
#include "pe32_image.h"

typedef struct {
    char module[STRONGHOLD_PE32_MODULE_NAME_BYTES];
    char name[STRONGHOLD_PE32_SYMBOL_NAME_BYTES];
    uint16_t ordinal;
    bool by_ordinal;
    uint32_t guest_stub_va;
} StrongholdWin32ImportBinding;

typedef struct {
    StrongholdWin32ImportBinding *bindings;
    size_t count;
    size_t capacity;
} StrongholdWin32ImportTable;

typedef enum {
    STRONGHOLD_WIN32_IMPORT_OK = 0,
    STRONGHOLD_WIN32_IMPORT_INVALID,
    STRONGHOLD_WIN32_IMPORT_FULL,
    STRONGHOLD_WIN32_IMPORT_DUPLICATE,
    STRONGHOLD_WIN32_IMPORT_UNRESOLVED,
    STRONGHOLD_WIN32_IMPORT_MEMORY_ERROR
} StrongholdWin32ImportResult;

bool stronghold_win32_import_table_init(
    StrongholdWin32ImportTable *table,
    StrongholdWin32ImportBinding *storage,
    size_t capacity);

StrongholdWin32ImportResult stronghold_win32_import_bind_name(
    StrongholdWin32ImportTable *table,
    const char *module,
    const char *name,
    uint32_t guest_stub_va);

StrongholdWin32ImportResult stronghold_win32_import_bind_ordinal(
    StrongholdWin32ImportTable *table,
    const char *module,
    uint16_t ordinal,
    uint32_t guest_stub_va);

bool stronghold_win32_import_resolve(
    const StrongholdWin32ImportTable *table,
    const StrongholdPe32Import *import,
    uint32_t *guest_stub_va);

/* Enumerate unresolved symbols without changing guest memory. If the output
 * buffer is too small, FULL is returned and unresolved_count reports the
 * required number of entries. */
StrongholdWin32ImportResult stronghold_win32_audit_pe_imports(
    const StrongholdPe32Import *imports,
    size_t import_count,
    const StrongholdWin32ImportTable *table,
    StrongholdPe32Import *unresolved_imports,
    size_t unresolved_capacity,
    size_t *unresolved_count);

/* Resolve every import before changing any IAT slot. The operation is
 * all-or-nothing for a valid bounded guest-memory arena. */
StrongholdWin32ImportResult stronghold_win32_bind_pe_imports(
    StrongholdGuestMemory *memory,
    const StrongholdPe32Import *imports,
    size_t import_count,
    const StrongholdWin32ImportTable *table,
    size_t *unresolved_index);

#endif
