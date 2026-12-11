#include "fatx_path_map.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define FATX_TSV_LINE_CAPACITY 600u

static unsigned char fold_path_char(unsigned char value)
{
    if (value == '/' || value == '\\')
        return (unsigned char)'\\';
    if (value >= (unsigned char)'A' && value <= (unsigned char)'Z')
        return (unsigned char)(value + ('a' - 'A'));
    /* Case folding for Russian names returned by FindFirstFileA in CP1251. */
    if (value >= 0xC0u && value <= 0xDFu)
        return (unsigned char)(value + 0x20u);
    if (value == 0xA8u)
        return 0xB8u;
    return value;
}

static bool path_equal(const char *left, const char *right)
{
    if (left == NULL || right == NULL)
        return left == right;
    while (*left != '\0' && *right != '\0') {
        if (fold_path_char((unsigned char)*left++) !=
            fold_path_char((unsigned char)*right++))
            return false;
    }
    return *left == *right;
}

static bool safe_relative_path(const char *path)
{
    const char *component;
    if (path == NULL || path[0] == '\0' ||
        path[0] == '/' || path[0] == '\\')
        return false;
    component = path;
    while (*component != '\0') {
        const char *start = component;
        while (*component != '\0' && *component != '/' && *component != '\\') {
            if (*component == '\t' || *component == '\r' || *component == '\n')
                return false;
            ++component;
        }
        const size_t length = (size_t)(component - start);
        if (length == 0u ||
            (length == 1u && start[0] == '.') ||
            (length == 2u && start[0] == '.' && start[1] == '.'))
            return false;
        if (*component != '\0')
            ++component;
    }
    return true;
}

static bool fatx_physical_path_safe(const char *path)
{
    static const char allowed[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
        "!#$%&'()-.@[]^_`{}~ ";
    if (path == NULL || strlen(path) > 200u || !safe_relative_path(path))
        return false;

    const char *component = path;
    while (*component != '\0') {
        const char *start = component;
        while (*component != '\0' && *component != '/' && *component != '\\') {
            if (strchr(allowed, (unsigned char)*component) == NULL)
                return false;
            ++component;
        }
        const size_t length = (size_t)(component - start);
        if (length == 0u || length > 37u)
            return false;
        if (*component != '\0')
            ++component;
    }
    return true;
}

void stronghold_fatx_path_map_init(StrongholdFatxPathMap *map)
{
    if (map != NULL)
        memset(map, 0, sizeof(*map));
}

void stronghold_fatx_path_map_free(StrongholdFatxPathMap *map)
{
    if (map == NULL)
        return;
    free(map->entries);
    memset(map, 0, sizeof(*map));
}

static bool append_entry(
    StrongholdFatxPathMap *map, const char *logical, const char *physical)
{
    size_t logical_length;
    size_t physical_length;
    if (map == NULL || logical == NULL || physical == NULL)
        return false;
    logical_length = strlen(logical);
    physical_length = strlen(physical);
    if (logical_length == 0u || physical_length == 0u ||
        logical_length >= STRONGHOLD_FATX_PATH_CAPACITY ||
        physical_length >= STRONGHOLD_FATX_PATH_CAPACITY ||
        !safe_relative_path(logical) || !fatx_physical_path_safe(physical) ||
        path_equal(logical, physical) ||
        map->count >= STRONGHOLD_FATX_PATH_MAX_ENTRIES)
        return false;

    for (size_t i = 0u; i < map->count; ++i) {
        if (path_equal(map->entries[i].logical, logical) ||
            path_equal(map->entries[i].physical, physical))
            return false;
    }

    if (map->count == map->capacity) {
        size_t capacity = map->capacity == 0u ? 16u : map->capacity * 2u;
        if (capacity > STRONGHOLD_FATX_PATH_MAX_ENTRIES)
            capacity = STRONGHOLD_FATX_PATH_MAX_ENTRIES;
        StrongholdFatxPathEntry *grown =
            (StrongholdFatxPathEntry *)realloc(
                map->entries, capacity * sizeof(*grown));
        if (grown == NULL)
            return false;
        map->entries = grown;
        map->capacity = capacity;
    }

    memcpy(map->entries[map->count].logical, logical, logical_length + 1u);
    memcpy(map->entries[map->count].physical, physical, physical_length + 1u);
    ++map->count;
    return true;
}

bool stronghold_fatx_path_map_load_buffer(
    StrongholdFatxPathMap *map, const void *bytes, size_t byte_count)
{
    const unsigned char *data = (const unsigned char *)bytes;
    size_t line_start = 0u;
    if (map == NULL || (bytes == NULL && byte_count != 0u))
        return false;
    stronghold_fatx_path_map_free(map);

    while (line_start < byte_count) {
        size_t line_end = line_start;
        size_t length;
        char line[FATX_TSV_LINE_CAPACITY];
        char *tab;
        while (line_end < byte_count && data[line_end] != '\n')
            ++line_end;
        length = line_end - line_start;
        if (length != 0u && data[line_start + length - 1u] == '\r')
            --length;
        if (length >= sizeof(line) ||
            (length != 0u && memchr(data + line_start, '\0', length) != NULL))
            goto fail;
        memcpy(line, data + line_start, length);
        line[length] = '\0';

        if (length != 0u && line[0] != '#') {
            tab = strchr(line, '\t');
            if (tab == NULL || strchr(tab + 1, '\t') != NULL)
                goto fail;
            *tab = '\0';
            if (!append_entry(map, line, tab + 1))
                goto fail;
        }
        line_start = line_end < byte_count ? line_end + 1u : byte_count;
    }
    return true;

fail:
    stronghold_fatx_path_map_free(map);
    return false;
}

static int copy_path(
    const char *source, char *destination, size_t destination_capacity)
{
    const size_t length = strlen(source);
    if (destination_capacity == 0u || length + 1u > destination_capacity)
        return -1;
    memcpy(destination, source, length + 1u);
    return 0;
}

int stronghold_fatx_path_resolve(
    const StrongholdFatxPathMap *map, const char *logical_path,
    char *physical_out, size_t physical_capacity)
{
    if (map == NULL || logical_path == NULL || physical_out == NULL ||
        physical_capacity == 0u)
        return -1;
    for (size_t i = 0u; i < map->count; ++i) {
        if (path_equal(map->entries[i].logical, logical_path))
            return copy_path(map->entries[i].physical, physical_out, physical_capacity) == 0
                ? 1 : -1;
    }
    return copy_path(logical_path, physical_out, physical_capacity) == 0 ? 0 : -1;
}

int stronghold_fatx_path_to_logical(
    const StrongholdFatxPathMap *map, const char *physical_path,
    char *logical_out, size_t logical_capacity)
{
    if (map == NULL || physical_path == NULL || logical_out == NULL ||
        logical_capacity == 0u)
        return -1;
    for (size_t i = 0u; i < map->count; ++i) {
        if (path_equal(map->entries[i].physical, physical_path))
            return copy_path(map->entries[i].logical, logical_out, logical_capacity) == 0
                ? 1 : -1;
    }
    return copy_path(physical_path, logical_out, logical_capacity) == 0 ? 0 : -1;
}
