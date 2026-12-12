#ifndef STRONGHOLD_FATX_PATH_MAP_H
#define STRONGHOLD_FATX_PATH_MAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STRONGHOLD_FATX_PATH_CAPACITY 256u
#define STRONGHOLD_FATX_PATH_MAX_ENTRIES 4096u

typedef struct {
    char logical[STRONGHOLD_FATX_PATH_CAPACITY];
    char physical[STRONGHOLD_FATX_PATH_CAPACITY];
    uint32_t size_bytes;
} StrongholdFatxPathEntry;

typedef struct {
    StrongholdFatxPathEntry *entries;
    size_t count;
    size_t capacity;
} StrongholdFatxPathMap;

void stronghold_fatx_path_map_init(StrongholdFatxPathMap *map);
void stronghold_fatx_path_map_free(StrongholdFatxPathMap *map);

/* TSV logical paths are CP1251 Win32-ANSI bytes; physical paths are ASCII FATX.
 * Current rows include the physical file size for virtual directory enumeration. */
bool stronghold_fatx_path_map_load_buffer(
    StrongholdFatxPathMap *map, const void *bytes, size_t byte_count);

/* Returns 1 when mapped, 0 when unchanged, and -1 for invalid/bounds errors. */
int stronghold_fatx_path_resolve(
    const StrongholdFatxPathMap *map, const char *logical_path,
    char *physical_out, size_t physical_capacity);
int stronghold_fatx_path_to_logical(
    const StrongholdFatxPathMap *map, const char *physical_path,
    char *logical_out, size_t logical_capacity);

/* Directory sharding helpers. The cursor is a map-entry index and starts at 0.
 * next_direct_child returns 1 for an entry, 0 at end, and -1 on invalid input. */
bool stronghold_fatx_path_map_directory_is_sharded(
    const StrongholdFatxPathMap *map, const char *logical_directory);
bool stronghold_fatx_path_map_is_shard_directory(
    const StrongholdFatxPathMap *map, const char *logical_directory,
    const char *physical_child_name);
int stronghold_fatx_path_map_next_direct_child(
    const StrongholdFatxPathMap *map, const char *logical_directory,
    size_t *cursor, char *name_out, size_t name_capacity,
    uint32_t *size_bytes_out);

#endif
