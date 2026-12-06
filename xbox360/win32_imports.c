#include "win32_imports.h"

#include <string.h>

static bool copy_ascii_identifier(char *destination, size_t capacity,
                                  const char *source)
{
    size_t length = 0u;
    if (destination == NULL || source == NULL || capacity < 2u)
        return false;
    while (source[length] != '\0') {
        const unsigned char ch = (unsigned char)source[length];
        if (ch < 0x20u || ch > 0x7Eu || length + 1u >= capacity)
            return false;
        destination[length] = (char)ch;
        ++length;
    }
    if (length == 0u)
        return false;
    destination[length] = '\0';
    return true;
}

static char ascii_lower(char ch)
{
    if (ch >= 'A' && ch <= 'Z')
        return (char)(ch + ('a' - 'A'));
    return ch;
}

static bool identifier_equal(const char *left, const char *right)
{
    if (left == NULL || right == NULL)
        return false;
    while (*left != '\0' && *right != '\0') {
        if (ascii_lower(*left) != ascii_lower(*right))
            return false;
        ++left;
        ++right;
    }
    return *left == '\0' && *right == '\0';
}

static bool symbol_equal(const char *left, const char *right)
{
    return left != NULL && right != NULL && strcmp(left, right) == 0;
}

static bool bounded_identifier_valid(const char *value, size_t capacity)
{
    if (value == NULL || capacity == 0u || value[0] == '\0')
        return false;
    for (size_t i = 0u; i < capacity; ++i) {
        const unsigned char ch = (unsigned char)value[i];
        if (ch == 0u)
            return true;
        if (ch < 0x20u || ch > 0x7Eu)
            return false;
    }
    return false;
}

static const char *module_basename(const char *module)
{
    const char *base = module;
    if (module == NULL)
        return NULL;
    for (const char *p = module; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
    }
    return base;
}

static bool module_equal(const char *left, const char *right)
{
    return identifier_equal(module_basename(left), module_basename(right));
}

bool stronghold_win32_import_table_init(
    StrongholdWin32ImportTable *table,
    StrongholdWin32ImportBinding *storage,
    size_t capacity)
{
    if (table == NULL || (capacity != 0u && storage == NULL))
        return false;
    table->bindings = storage;
    table->count = 0u;
    table->capacity = capacity;
    return true;
}

static StrongholdWin32ImportResult add_binding(
    StrongholdWin32ImportTable *table,
    const char *module,
    const char *name,
    uint16_t ordinal,
    bool by_ordinal,
    uint32_t guest_stub_va)
{
    char module_copy[STRONGHOLD_PE32_MODULE_NAME_BYTES];
    char name_copy[STRONGHOLD_PE32_SYMBOL_NAME_BYTES] = { 0 };

    if (table == NULL || table->count > table->capacity ||
        (table->capacity != 0u && table->bindings == NULL) ||
        !copy_ascii_identifier(module_copy, sizeof(module_copy), module) ||
        guest_stub_va == 0u ||
        (by_ordinal ? ordinal == 0u :
         !copy_ascii_identifier(name_copy, sizeof(name_copy), name)))
        return STRONGHOLD_WIN32_IMPORT_INVALID;

    for (size_t i = 0u; i < table->count; ++i) {
        const StrongholdWin32ImportBinding *const binding = &table->bindings[i];
        if (binding->by_ordinal == by_ordinal &&
            module_equal(binding->module, module_copy) &&
            (by_ordinal ? binding->ordinal == ordinal :
             symbol_equal(binding->name, name_copy)))
            return STRONGHOLD_WIN32_IMPORT_DUPLICATE;
    }
    if (table->count == table->capacity)
        return STRONGHOLD_WIN32_IMPORT_FULL;

    StrongholdWin32ImportBinding *const binding =
        &table->bindings[table->count++];
    memset(binding, 0, sizeof(*binding));
    memcpy(binding->module, module_copy, strlen(module_copy) + 1u);
    memcpy(binding->name, name_copy, strlen(name_copy) + 1u);
    binding->ordinal = ordinal;
    binding->by_ordinal = by_ordinal;
    binding->guest_stub_va = guest_stub_va;
    return STRONGHOLD_WIN32_IMPORT_OK;
}

StrongholdWin32ImportResult stronghold_win32_import_bind_name(
    StrongholdWin32ImportTable *table,
    const char *module,
    const char *name,
    uint32_t guest_stub_va)
{
    return add_binding(table, module, name, 0u, false, guest_stub_va);
}

StrongholdWin32ImportResult stronghold_win32_import_bind_ordinal(
    StrongholdWin32ImportTable *table,
    const char *module,
    uint16_t ordinal,
    uint32_t guest_stub_va)
{
    return add_binding(table, module, NULL, ordinal, true, guest_stub_va);
}

bool stronghold_win32_import_resolve(
    const StrongholdWin32ImportTable *table,
    const StrongholdPe32Import *import,
    uint32_t *guest_stub_va)
{
    if (table == NULL || import == NULL || guest_stub_va == NULL ||
        table->count > table->capacity ||
        (table->capacity != 0u && table->bindings == NULL) ||
        !bounded_identifier_valid(import->module, sizeof(import->module)) ||
        (!import->by_ordinal &&
         !bounded_identifier_valid(import->name, sizeof(import->name))))
        return false;

    for (size_t i = 0u; i < table->count; ++i) {
        const StrongholdWin32ImportBinding *const binding = &table->bindings[i];
        if (binding->by_ordinal == import->by_ordinal &&
            module_equal(binding->module, import->module) &&
            (import->by_ordinal ? binding->ordinal == import->ordinal :
             symbol_equal(binding->name, import->name))) {
            if (binding->guest_stub_va == 0u)
                return false;
            *guest_stub_va = binding->guest_stub_va;
            return true;
        }
    }
    return false;
}


StrongholdWin32ImportResult stronghold_win32_audit_pe_imports(
    const StrongholdPe32Import *imports,
    size_t import_count,
    const StrongholdWin32ImportTable *table,
    StrongholdPe32Import *unresolved_imports,
    size_t unresolved_capacity,
    size_t *unresolved_count)
{
    if (unresolved_count != NULL)
        *unresolved_count = 0u;
    if ((import_count != 0u && imports == NULL) || table == NULL ||
        unresolved_count == NULL ||
        (unresolved_capacity != 0u && unresolved_imports == NULL) ||
        table->count > table->capacity ||
        (table->capacity != 0u && table->bindings == NULL))
        return STRONGHOLD_WIN32_IMPORT_INVALID;

    size_t missing = 0u;
    for (size_t i = 0u; i < import_count; ++i) {
        const StrongholdPe32Import *const import = &imports[i];
        if (!bounded_identifier_valid(
                import->module, sizeof(import->module)) ||
            (import->by_ordinal
                ? import->ordinal == 0u
                : !bounded_identifier_valid(
                    import->name, sizeof(import->name))))
            return STRONGHOLD_WIN32_IMPORT_INVALID;

        uint32_t stub_va = 0u;
        if (!stronghold_win32_import_resolve(table, import, &stub_va)) {
            if (missing < unresolved_capacity)
                unresolved_imports[missing] = *import;
            ++missing;
        }
    }
    *unresolved_count = missing;
    return missing > unresolved_capacity
        ? STRONGHOLD_WIN32_IMPORT_FULL
        : STRONGHOLD_WIN32_IMPORT_OK;
}

StrongholdWin32ImportResult stronghold_win32_bind_pe_imports(
    StrongholdGuestMemory *memory,
    const StrongholdPe32Import *imports,
    size_t import_count,
    const StrongholdWin32ImportTable *table,
    size_t *unresolved_index)
{
    if (unresolved_index != NULL)
        *unresolved_index = SIZE_MAX;
    if (memory == NULL || memory->bytes == NULL ||
        (import_count != 0u && imports == NULL) ||
        table == NULL || table->count > table->capacity ||
        (table->capacity != 0u && table->bindings == NULL))
        return STRONGHOLD_WIN32_IMPORT_INVALID;

    /* Validate all symbols and all IAT slots before writing the first slot. */
    for (size_t i = 0u; i < import_count; ++i) {
        uint32_t stub_va = 0u;
        uint32_t old_value = 0u;
        if (!stronghold_win32_import_resolve(table, &imports[i], &stub_va)) {
            if (unresolved_index != NULL)
                *unresolved_index = i;
            return STRONGHOLD_WIN32_IMPORT_UNRESOLVED;
        }
        if ((imports[i].iat_guest_va & 3u) != 0u)
            return STRONGHOLD_WIN32_IMPORT_INVALID;
        if (!stronghold_guest_read32(memory, imports[i].iat_guest_va,
                                     &old_value))
            return STRONGHOLD_WIN32_IMPORT_MEMORY_ERROR;
        const uint64_t current_start = imports[i].iat_guest_va;
        const uint64_t current_end = current_start + sizeof(uint32_t);
        for (size_t j = 0u; j < i; ++j) {
            const uint64_t previous_start = imports[j].iat_guest_va;
            const uint64_t previous_end = previous_start + sizeof(uint32_t);
            if (current_start < previous_end &&
                previous_start < current_end)
                return STRONGHOLD_WIN32_IMPORT_INVALID;
        }
    }

    for (size_t i = 0u; i < import_count; ++i) {
        uint32_t stub_va = 0u;
        if (!stronghold_win32_import_resolve(table, &imports[i], &stub_va) ||
            !stronghold_guest_write32(memory, imports[i].iat_guest_va, stub_va))
            return STRONGHOLD_WIN32_IMPORT_MEMORY_ERROR;
    }
    return STRONGHOLD_WIN32_IMPORT_OK;
}
