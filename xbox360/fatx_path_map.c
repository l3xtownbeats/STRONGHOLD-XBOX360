#include "fatx_path_map.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FATX_TSV_LINE_CAPACITY 600u

static unsigned char fold_path_char(unsigned char value)
{
    if (value == '/' || value == '\\')
        return (unsigned char)'\\';
    if (value >= (unsigned char)'A' && value <= (unsigned char)'Z')
        return (unsigned char)(value + ('a' - 'A'));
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

static bool path_prefix_equal(const char *path, const char *prefix)
{
    if (path == NULL || prefix == NULL)
        return false;
    while (*prefix != '\0') {
        if (*path == '\0' ||
            fold_path_char((unsigned char)*path++) !=
            fold_path_char((unsigned char)*prefix++))
            return false;
    }
    return true;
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
        "!#$%&'()-.@[]^`{}~ ";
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

static bool parse_size_bytes(const char *text, uint32_t *size_bytes)
{
    uint64_t value = 0u;
    if (text == NULL || size_bytes == NULL || *text == '\0')
        return false;
    for (const unsigned char *cursor = (const unsigned char *)text;
         *cursor != '\0'; ++cursor) {
        if (*cursor < (unsigned char)'0' || *cursor > (unsigned char)'9')
            return false;
        const uint64_t digit = (uint64_t)(*cursor - (unsigned char)'0');
        if (value > ((uint64_t)UINT32_MAX - digit) / 10u)
            return false;
        value = value * 10u + digit;
    }
    *size_bytes = (uint32_t)value;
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
    StrongholdFatxPathMap *map,
    const char *logical,
    const char *physical,
    uint32_t size_bytes)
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
    map->entries[map->count].size_bytes = size_bytes;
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
        char *first_tab;
        char *second_tab;
        uint32_t size_bytes = 0u;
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
            first_tab = strchr(line, '\t');
            if (first_tab == NULL)
                goto fail;
            second_tab = strchr(first_tab + 1, '\t');
            if (second_tab == NULL || strchr(second_tab + 1, '\t') != NULL)
                goto fail;
            *first_tab = '\0';
            *second_tab = '\0';
            if (!parse_size_bytes(second_tab + 1, &size_bytes) ||
                !append_entry(map, line, first_tab + 1, size_bytes))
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

static bool path_after_directory(
    const char *path, const char *directory, const char **relative_out)
{
    char prefix[STRONGHOLD_FATX_PATH_CAPACITY];
    int written;
    if (path == NULL || directory == NULL || relative_out == NULL)
        return false;
    if (directory[0] == '\0') {
        *relative_out = path;
        return *path != '\0' && strchr(path, '/') == NULL &&
               strchr(path, '\\') == NULL;
    }
    written = snprintf(prefix, sizeof(prefix), "%s/", directory);
    if (written <= 0 || (size_t)written >= sizeof(prefix) ||
        !path_prefix_equal(path, prefix))
        return false;
    *relative_out = path + (size_t)written;
    return **relative_out != '\0';
}

static bool path_is_direct_child(
    const char *path, const char *directory, const char **name_out)
{
    const char *relative = NULL;
    if (!path_after_directory(path, directory, &relative) ||
        strchr(relative, '/') != NULL || strchr(relative, '\\') != NULL)
        return false;
    if (name_out != NULL)
        *name_out = relative;
    return true;
}

bool stronghold_fatx_path_map_directory_is_sharded(
    const StrongholdFatxPathMap *map, const char *logical_directory)
{
    if (map == NULL || logical_directory == NULL)
        return false;
    for (size_t i = 0u; i < map->count; ++i) {
        const char *logical_name = NULL;
        const char *physical_relative = NULL;
        if (path_is_direct_child(
                map->entries[i].logical, logical_directory, &logical_name) &&
            path_after_directory(
                map->entries[i].physical, logical_directory, &physical_relative) &&
            (strchr(physical_relative, '/') != NULL ||
             strchr(physical_relative, '\\') != NULL))
            return true;
    }
    return false;
}

bool stronghold_fatx_path_map_is_shard_directory(
    const StrongholdFatxPathMap *map, const char *logical_directory,
    const char *physical_child_name)
{
    char prefix[STRONGHOLD_FATX_PATH_CAPACITY];
    int written;
    if (map == NULL || logical_directory == NULL ||
        physical_child_name == NULL || physical_child_name[0] == '\0' ||
        strchr(physical_child_name, '/') != NULL ||
        strchr(physical_child_name, '\\') != NULL)
        return false;
    written = snprintf(
        prefix, sizeof(prefix), "%s/%s/", logical_directory, physical_child_name);
    if (written <= 0 || (size_t)written >= sizeof(prefix))
        return false;
    for (size_t i = 0u; i < map->count; ++i) {
        const char *logical_name = NULL;
        if (path_is_direct_child(map->entries[i].logical, logical_directory, &logical_name) &&
            path_prefix_equal(map->entries[i].physical, prefix))
            return true;
    }
    return false;
}

int stronghold_fatx_path_map_next_direct_child(
    const StrongholdFatxPathMap *map, const char *logical_directory,
    size_t *cursor, char *name_out, size_t name_capacity,
    uint32_t *size_bytes_out)
{
    if (map == NULL || logical_directory == NULL || cursor == NULL ||
        name_out == NULL || name_capacity == 0u || size_bytes_out == NULL)
        return -1;
    while (*cursor < map->count) {
        const StrongholdFatxPathEntry *entry = &map->entries[(*cursor)++];
        const char *name = NULL;
        if (!path_is_direct_child(entry->logical, logical_directory, &name))
            continue;
        const size_t length = strlen(name);
        if (length + 1u > name_capacity)
            return -1;
        memcpy(name_out, name, length + 1u);
        *size_bytes_out = entry->size_bytes;
        return 1;
    }
    return 0;
}
