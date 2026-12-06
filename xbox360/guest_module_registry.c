#include "guest_module_registry.h"

#include <stdlib.h>
#include <string.h>

static bool copy_module_name(char *destination, size_t capacity,
                             const char *source)
{
    if (destination == NULL || source == NULL || capacity < 2u)
        return false;
    const char *base = source;
    for (const char *p = source; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
    }
    size_t length = 0u;
    while (base[length] != '\0') {
        const unsigned char ch = (unsigned char)base[length];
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

static char ascii_lower(char value)
{
    return value >= 'A' && value <= 'Z'
        ? (char)(value + ('a' - 'A')) : value;
}

static bool module_name_equal(const char *left, const char *right)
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

bool stronghold_guest_module_registry_init(
    StrongholdGuestModuleRegistry *registry,
    StrongholdGuestModule *storage,
    size_t capacity)
{
    if (registry == NULL || capacity > STRONGHOLD_GUEST_MODULE_MAX_COUNT ||
        (capacity != 0u && storage == NULL))
        return false;
    registry->modules = storage;
    registry->count = 0u;
    registry->capacity = capacity;
    return true;
}

StrongholdGuestModuleResult stronghold_guest_module_register(
    StrongholdGuestModuleRegistry *registry,
    const char *module_name,
    const StrongholdPe32Image *image)
{
    char normalized[STRONGHOLD_PE32_MODULE_NAME_BYTES];
    if (registry == NULL || image == NULL ||
        registry->count > registry->capacity ||
        (registry->capacity != 0u && registry->modules == NULL) ||
        !copy_module_name(normalized, sizeof(normalized), module_name) ||
        image->machine != STRONGHOLD_PE32_MACHINE_I386 ||
        image->image_base == 0u || image->size_of_image == 0u ||
        (uint64_t)image->image_base + image->size_of_image >
            (uint64_t)UINT32_MAX + 1u)
        return STRONGHOLD_GUEST_MODULE_INVALID;

    for (size_t i = 0u; i < registry->count; ++i) {
        if (module_name_equal(registry->modules[i].name, normalized))
            return STRONGHOLD_GUEST_MODULE_DUPLICATE;
    }
    if (registry->count == registry->capacity)
        return STRONGHOLD_GUEST_MODULE_FULL;

    StrongholdGuestModule *const module =
        &registry->modules[registry->count++];
    memset(module, 0, sizeof(*module));
    memcpy(module->name, normalized, strlen(normalized) + 1u);
    module->image = *image;
    return STRONGHOLD_GUEST_MODULE_OK;
}

const StrongholdPe32Image *stronghold_guest_module_find(
    const StrongholdGuestModuleRegistry *registry,
    const char *module_name)
{
    char normalized[STRONGHOLD_PE32_MODULE_NAME_BYTES];
    if (registry == NULL || registry->count > registry->capacity ||
        (registry->capacity != 0u && registry->modules == NULL) ||
        !copy_module_name(normalized, sizeof(normalized), module_name))
        return NULL;
    for (size_t i = 0u; i < registry->count; ++i) {
        if (module_name_equal(registry->modules[i].name, normalized))
            return &registry->modules[i].image;
    }
    return NULL;
}

static StrongholdGuestModuleResult resolve_import(
    const StrongholdGuestMemory *memory,
    const StrongholdPe32Import *import,
    const StrongholdGuestModuleRegistry *registry,
    const StrongholdWin32ImportTable *hle_bindings,
    uint32_t *resolved_va)
{
    const StrongholdPe32Image *const module =
        stronghold_guest_module_find(registry, import->module);
    if (module != NULL) {
        const StrongholdPe32ExportResult result = import->by_ordinal
            ? stronghold_pe32_find_export_by_ordinal(
                memory, module, import->ordinal, resolved_va)
            : stronghold_pe32_find_export_by_name(
                memory, module, import->name, resolved_va);
        if (result == STRONGHOLD_PE32_EXPORT_FOUND)
            return STRONGHOLD_GUEST_MODULE_OK;
        if (result == STRONGHOLD_PE32_EXPORT_FORWARDED)
            return STRONGHOLD_GUEST_MODULE_FORWARDER_UNSUPPORTED;
        if (result == STRONGHOLD_PE32_EXPORT_NOT_FOUND)
            return STRONGHOLD_GUEST_MODULE_EXPORT_NOT_FOUND;
        return STRONGHOLD_GUEST_MODULE_MEMORY_ERROR;
    }

    if (hle_bindings != NULL &&
        stronghold_win32_import_resolve(hle_bindings, import, resolved_va))
        return STRONGHOLD_GUEST_MODULE_OK;
    return STRONGHOLD_GUEST_MODULE_NOT_FOUND;
}

StrongholdGuestModuleResult stronghold_guest_module_bind_imports(
    StrongholdGuestMemory *memory,
    const StrongholdPe32Image *importing_image,
    const StrongholdGuestModuleRegistry *registry,
    const StrongholdWin32ImportTable *hle_bindings,
    size_t *unresolved_index)
{
    if (unresolved_index != NULL)
        *unresolved_index = SIZE_MAX;
    if (memory == NULL || memory->bytes == NULL || importing_image == NULL ||
        registry == NULL || registry->count > registry->capacity ||
        (registry->capacity != 0u && registry->modules == NULL) ||
        (hle_bindings != NULL &&
         (hle_bindings->count > hle_bindings->capacity ||
          (hle_bindings->capacity != 0u && hle_bindings->bindings == NULL))) ||
        !stronghold_guest_memory_contains(
            memory, importing_image->image_base,
            importing_image->size_of_image))
        return STRONGHOLD_GUEST_MODULE_INVALID;

    size_t import_count = 0u;
    if (!stronghold_pe32_collect_imports(
            memory, importing_image, NULL, 0u, &import_count) ||
        import_count > STRONGHOLD_PE32_MAX_IMPORTS)
        return STRONGHOLD_GUEST_MODULE_INVALID;
    if (import_count == 0u)
        return STRONGHOLD_GUEST_MODULE_OK;

    StrongholdPe32Import *const imports =
        (StrongholdPe32Import *)calloc(import_count, sizeof(*imports));
    uint32_t *const resolved =
        (uint32_t *)calloc(import_count, sizeof(*resolved));
    if (imports == NULL || resolved == NULL) {
        free(imports);
        free(resolved);
        return STRONGHOLD_GUEST_MODULE_MEMORY_ERROR;
    }

    size_t collected = 0u;
    if (!stronghold_pe32_collect_imports(
            memory, importing_image, imports, import_count, &collected) ||
        collected != import_count) {
        free(imports);
        free(resolved);
        return STRONGHOLD_GUEST_MODULE_INVALID;
    }

    StrongholdGuestModuleResult result = STRONGHOLD_GUEST_MODULE_OK;
    for (size_t i = 0u; i < import_count; ++i) {
        result = resolve_import(
            memory, &imports[i], registry, hle_bindings, &resolved[i]);
        if (result != STRONGHOLD_GUEST_MODULE_OK) {
            if (unresolved_index != NULL)
                *unresolved_index = i;
            free(imports);
            free(resolved);
            return result;
        }
        if (resolved[i] == 0u || (imports[i].iat_guest_va & 3u) != 0u) {
            free(imports);
            free(resolved);
            return STRONGHOLD_GUEST_MODULE_INVALID;
        }
        uint32_t ignored = 0u;
        if (!stronghold_guest_read32(
                memory, imports[i].iat_guest_va, &ignored)) {
            free(imports);
            free(resolved);
            return STRONGHOLD_GUEST_MODULE_MEMORY_ERROR;
        }
        const uint64_t current_start = imports[i].iat_guest_va;
        const uint64_t current_end = current_start + sizeof(uint32_t);
        for (size_t j = 0u; j < i; ++j) {
            const uint64_t previous_start = imports[j].iat_guest_va;
            const uint64_t previous_end = previous_start + sizeof(uint32_t);
            if (current_start < previous_end &&
                previous_start < current_end) {
                free(imports);
                free(resolved);
                return STRONGHOLD_GUEST_MODULE_INVALID;
            }
        }
    }

    for (size_t i = 0u; i < import_count; ++i) {
        if (!stronghold_guest_write32(
                memory, imports[i].iat_guest_va, resolved[i])) {
            free(imports);
            free(resolved);
            return STRONGHOLD_GUEST_MODULE_MEMORY_ERROR;
        }
    }

    free(imports);
    free(resolved);
    return STRONGHOLD_GUEST_MODULE_OK;
}
