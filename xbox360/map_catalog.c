#include "map_catalog.h"

#include <stddef.h>
#include <string.h>

static char ascii_lower(char value)
{
    if (value >= 'A' && value <= 'Z')
        return (char)(value + ('a' - 'A'));
    return value;
}

static uint8_t cp1251_upper(uint8_t value)
{
    if (value >= (uint8_t)'a' && value <= (uint8_t)'z')
        return (uint8_t)(value - 0x20u);
    if (value >= 0xE0u)
        return (uint8_t)(value - 0x20u);
    if (value == 0xB8u)
        return 0xA8u;
    return value;
}

static bool cp1251_filename_byte_valid(uint8_t value)
{
    return (value >= 0x20u && value <= 0x7Eu) ||
        value == 0xA8u || value == 0xB8u ||
        (value >= 0xC0u && value <= 0xFFu);
}

static int cp1251_case_compare(const char *left, const char *right)
{
    if (left == NULL || right == NULL)
        return left == right ? 0 : (left == NULL ? -1 : 1);
    while (*left != '\0' && *right != '\0') {
        const uint8_t a = cp1251_upper((uint8_t)*left++);
        const uint8_t b = cp1251_upper((uint8_t)*right++);
        if (a != b)
            return a < b ? -1 : 1;
    }
    if (*left == *right)
        return 0;
    return *left == '\0' ? -1 : 1;
}

static bool cp1251_codepoint(uint8_t value, uint32_t *codepoint)
{
    if (codepoint == NULL)
        return false;
    if (value <= 0x7Eu && value >= 0x20u) {
        *codepoint = value;
        return true;
    }
    if (value == 0xA8u) {
        *codepoint = 0x0401u;
        return true;
    }
    if (value == 0xB8u) {
        *codepoint = 0x0451u;
        return true;
    }
    if (value >= 0xC0u && value <= 0xDFu) {
        *codepoint = 0x0410u + (uint32_t)(value - 0xC0u);
        return true;
    }
    if (value >= 0xE0u) {
        *codepoint = 0x0430u + (uint32_t)(value - 0xE0u);
        return true;
    }
    return false;
}

bool stronghold_map_catalog_filename_utf8(
    const char *cp1251_name, char *output, size_t output_capacity)
{
    if (output != NULL && output_capacity != 0u)
        output[0] = '\0';
    if (cp1251_name == NULL || output == NULL || output_capacity == 0u)
        return false;

    size_t used = 0u;
    for (size_t i = 0u; cp1251_name[i] != '\0'; ++i) {
        uint32_t codepoint = 0u;
        if (!cp1251_codepoint((uint8_t)cp1251_name[i], &codepoint))
            goto fail;

        if (codepoint <= 0x7Fu) {
            if (used + 1u >= output_capacity)
                goto fail;
            output[used++] = (char)codepoint;
        } else if (codepoint <= 0x7FFu) {
            if (used + 2u >= output_capacity)
                goto fail;
            output[used++] = (char)(0xC0u | (codepoint >> 6));
            output[used++] = (char)(0x80u | (codepoint & 0x3Fu));
        } else {
            if (used + 3u >= output_capacity)
                goto fail;
            output[used++] = (char)(0xE0u | (codepoint >> 12));
            output[used++] = (char)(0x80u | ((codepoint >> 6) & 0x3Fu));
            output[used++] = (char)(0x80u | (codepoint & 0x3Fu));
        }
    }
    if (used == 0u)
        goto fail;
    output[used] = '\0';
    return true;

fail:
    output[0] = '\0';
    return false;
}

static bool suffix_is_map(const char *name)
{
    const size_t length = name != NULL ? strlen(name) : 0u;
    if (length <= 4u)
        return false;
    const size_t dot = length - 4u;
    return name[dot] == '.' &&
        ascii_lower(name[dot + 1u]) == 'm' &&
        ascii_lower(name[dot + 2u]) == 'a' &&
        ascii_lower(name[dot + 3u]) == 'p';
}

static bool valid_path(const char *path, const char **filename)
{
    static const char prefix[] = "game:/GameData/maps/";
    static const size_t prefix_bytes = sizeof(prefix) - 1u;
    if (path == NULL || filename == NULL)
        return false;
    const size_t length = strlen(path);
    if (length <= prefix_bytes || length >= STRONGHOLD_MAP_CATALOG_PATH_BYTES)
        return false;
    for (size_t i = 0u; i < prefix_bytes; ++i) {
        if (ascii_lower(path[i]) != ascii_lower(prefix[i]))
            return false;
    }
    const char *base = path + prefix_bytes;
    const size_t base_length = length - prefix_bytes;
    if (base_length >= STRONGHOLD_MAP_CATALOG_NAME_BYTES ||
        strchr(base, '/') != NULL || strchr(base, '\\') != NULL ||
        strcmp(base, ".") == 0 || strcmp(base, "..") == 0 ||
        !suffix_is_map(base))
        return false;
    for (size_t i = 0u; i < base_length; ++i) {
        const uint8_t value = (uint8_t)base[i];
        if (!cp1251_filename_byte_valid(value))
            return false;
    }
    *filename = base;
    return true;
}

void stronghold_map_catalog_init(StrongholdMapCatalog *catalog)
{
    if (catalog != NULL)
        *catalog = (StrongholdMapCatalog){0};
}

bool stronghold_map_catalog_add(StrongholdMapCatalog *catalog, const char *path)
{
    const char *filename = NULL;
    if (catalog == NULL || catalog->finalized ||
        catalog->count >= STRONGHOLD_MAP_CATALOG_MAX_MAPS ||
        !valid_path(path, &filename))
        return false;
    for (uint32_t i = 0u; i < catalog->count; ++i) {
        if (cp1251_case_compare(catalog->entries[i].filename, filename) == 0)
            return false;
    }
    StrongholdMapCatalogEntry *entry = &catalog->entries[catalog->count];
    const size_t path_bytes = strlen(path);
    const size_t name_bytes = strlen(filename);
    memcpy(entry->path, path, path_bytes + 1u);
    memcpy(entry->filename, filename, name_bytes + 1u);
    ++catalog->count;
    return true;
}

bool stronghold_map_catalog_finalize(StrongholdMapCatalog *catalog)
{
    if (catalog == NULL || catalog->finalized || catalog->count == 0u)
        return false;
    for (uint32_t i = 1u; i < catalog->count; ++i) {
        StrongholdMapCatalogEntry value = catalog->entries[i];
        uint32_t j = i;
        while (j != 0u &&
               cp1251_case_compare(catalog->entries[j - 1u].filename,
                                  value.filename) > 0) {
            catalog->entries[j] = catalog->entries[j - 1u];
            --j;
        }
        catalog->entries[j] = value;
    }
    catalog->finalized = true;
    return true;
}

uint32_t stronghold_map_catalog_count(const StrongholdMapCatalog *catalog)
{
    return catalog != NULL && catalog->finalized ? catalog->count : 0u;
}

const StrongholdMapCatalogEntry *stronghold_map_catalog_get(
    const StrongholdMapCatalog *catalog, uint32_t index)
{
    if (catalog == NULL || !catalog->finalized || index >= catalog->count)
        return NULL;
    return &catalog->entries[index];
}

uint32_t stronghold_map_catalog_find_filename(
    const StrongholdMapCatalog *catalog, const char *filename)
{
    if (catalog == NULL || !catalog->finalized || filename == NULL)
        return UINT32_MAX;
    for (uint32_t i = 0u; i < catalog->count; ++i) {
        if (cp1251_case_compare(catalog->entries[i].filename, filename) == 0)
            return i;
    }
    return UINT32_MAX;
}
