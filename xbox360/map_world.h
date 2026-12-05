#ifndef STRONGHOLD_MAP_WORLD_H
#define STRONGHOLD_MAP_WORLD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "map_tiles.h"
enum {
    STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES=STRONGHOLD_MAP_SERIALIZED_TILE_COUNT*4,
    STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES=STRONGHOLD_MAP_SERIALIZED_TILE_COUNT,
    STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES=STRONGHOLD_MAP_SERIALIZED_TILE_COUNT,
    STRONGHOLD_MAP_WORLD_STORAGE_BYTES=STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES+
        STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES+STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES
};
typedef enum {
    STRONGHOLD_MAP_WORLD_OK=0, STRONGHOLD_MAP_WORLD_INVALID_ARGUMENT,
    STRONGHOLD_MAP_WORLD_INVALID_CONTAINER, STRONGHOLD_MAP_WORLD_MISSING_SECTION,
    STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH, STRONGHOLD_MAP_WORLD_STORAGE_TOO_SMALL,
    STRONGHOLD_MAP_WORLD_SECTION_DECODE_FAILED
} StrongholdMapWorldStatus;
/*
 * section_1003 is the observed uint32 stream. section_1005/1045 are exposed
 * as raw candidate bytes only; no Stronghold-2001 terrain/height semantics
 * are assigned until their meaning is independently verified.
 */
typedef struct {
    uint32_t serialized_index, section_1003, section_1005, section_1045;
} StrongholdMapWorldTile;
/* Caller-owned storage backs this immutable, decoded 80,400-tile view. */
typedef struct {
    bool loaded;
    uint32_t map_version_tag, section_count;
    size_t directory_offset, storage_bytes;
    StrongholdMapTileLayer section_1003, section_1005, section_1045;
} StrongholdMapWorld;
size_t stronghold_map_world_required_storage(void);
StrongholdMapWorldStatus stronghold_map_world_load(
    const uint8_t *file_data, size_t file_size,
    uint8_t *storage, size_t storage_capacity, StrongholdMapWorld *world);
bool stronghold_map_world_get_tile_by_index(
    const StrongholdMapWorld *world, uint32_t serialized_index,
    StrongholdMapWorldTile *tile);
bool stronghold_map_world_get_tile(
    const StrongholdMapWorld *world, uint32_t tile_x, uint32_t tile_y,
    StrongholdMapWorldTile *tile);
#endif
