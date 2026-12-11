#ifndef STRONGHOLD_FATX_PATH_MAP_H
#define STRONGHOLD_FATX_PATH_MAP_H

#include <stdbool.h>
#include <stddef.h>

#define STRONGHOLD_FATX_PATH_CAPACITY 256u
#define STRONGHOLD_FATX_PATH_MAX_ENTRIES 4096u

typedef struct {
    char logical[STRONGHOLD_FATX_PATH_CAPACITY];
    char physical[STRONGHOLD_FATX_PATH_CAPACITY];
} StrongholdFatxPathEntry;

typedef struct {
    StrongholdFatxPathEntry *entries;
    size_t count;
    size_t capacity;
} StrongholdFatxPathMap;

void stronghold_fatx_path_map_init(StrongholdFatxPathMap *map);
void stronghold_fatx_path_map_free(StrongholdFatxPathMap *map);

/* The TSV has CP1251 logical paths (Win32 ANSI) and ASCII FATX physical paths. */
bool stronghold_fatx_path_map_load_buffer(
    StrongholdFatxPathMap *map, const void *bytes, size_t byte_count);

/* Returns 1 when mapped, 0 when unchanged, and -1 for invalid/bounds errors. */
int stronghold_fatx_path_resolve(
    const StrongholdFatxPathMap *map, const char *logical_path,
    char *physical_out, size_t physical_capacity);
int stronghold_fatx_path_to_logical(
    const StrongholdFatxPathMap *map, const char *physical_path,
    char *logical_out, size_t logical_capacity);

#endif
