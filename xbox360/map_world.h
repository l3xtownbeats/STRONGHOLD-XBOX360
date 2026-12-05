#ifndef STRONGHOLD_MAP_WORLD_H
#define STRONGHOLD_MAP_WORLD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "map_tiles.h"
enum {
    STRONGHOLD_MAP_WORLD_SECTION_1001_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 2,
    STRONGHOLD_MAP_WORLD_SECTION_1002_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 2,
    STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 4,
    STRONGHOLD_MAP_WORLD_SECTION_1004_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 2,
    STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT,
    STRONGHOLD_MAP_WORLD_SECTION_1006_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT,
    STRONGHOLD_MAP_WORLD_SECTION_1008_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 2,
    STRONGHOLD_MAP_WORLD_SECTION_1036_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 2,
    STRONGHOLD_MAP_WORLD_SECTION_1037_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT,
    STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT,
    STRONGHOLD_MAP_WORLD_STORAGE_BYTES =
        STRONGHOLD_MAP_WORLD_SECTION_1001_BYTES +
        STRONGHOLD_MAP_WORLD_SECTION_1002_BYTES +
        STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES +
        STRONGHOLD_MAP_WORLD_SECTION_1004_BYTES +
        STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES +
        STRONGHOLD_MAP_WORLD_SECTION_1006_BYTES +
        STRONGHOLD_MAP_WORLD_SECTION_1008_BYTES +
        STRONGHOLD_MAP_WORLD_SECTION_1036_BYTES +
        STRONGHOLD_MAP_WORLD_SECTION_1037_BYTES +
        STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES
};
typedef enum {
    STRONGHOLD_MAP_WORLD_OK = 0,
    STRONGHOLD_MAP_WORLD_INVALID_ARGUMENT,
    STRONGHOLD_MAP_WORLD_INVALID_CONTAINER,
    STRONGHOLD_MAP_WORLD_MISSING_SECTION,
    STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH,
    STRONGHOLD_MAP_WORLD_STORAGE_TOO_SMALL,
    STRONGHOLD_MAP_WORLD_SECTION_DECODE_FAILED
} StrongholdMapWorldStatus;
/* Typed raw values: numeric section IDs are retained until game semantics are proven. */
typedef struct {
    uint32_t serialized_index;
    uint16_t section_1001, section_1002;
    uint32_t section_1003;
    uint16_t section_1004;
    uint8_t section_1005, section_1006;
    uint16_t section_1008, section_1036;
    uint8_t section_1037, section_1045;
} StrongholdMapWorldTile;
typedef struct {
    bool loaded;
    uint32_t map_version_tag, section_count;
    size_t directory_offset, storage_bytes;
    StrongholdMapTileLayer section_1001, section_1002, section_1003;
    StrongholdMapTileLayer section_1004, section_1005, section_1006;
    StrongholdMapTileLayer section_1008, section_1036, section_1037, section_1045;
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
