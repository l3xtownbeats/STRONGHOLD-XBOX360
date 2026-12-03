#ifndef STRONGHOLD_MAP_TILES_H
#define STRONGHOLD_MAP_TILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { STRONGHOLD_MAP_SERIALIZED_TILE_COUNT = 80400 };

typedef struct {
    const uint8_t *data;
    size_t byte_count;
    uint32_t element_count;
    uint8_t element_width;
} StrongholdMapTileLayer;

typedef struct {
    uint16_t serialized_row;
    uint16_t serialized_column;
    uint16_t row_length;
    uint16_t screen_x;
    uint16_t screen_y;
} StrongholdMapTilePosition;

/*
 * A tile layer is the 80,400-value serialized Stronghold world grid. Values
 * are stored little-endian at 1, 2, or 4 bytes each.
 */
bool stronghold_map_tile_layer_init(
    const uint8_t *data,
    size_t byte_count,
    uint8_t element_width,
    StrongholdMapTileLayer *layer);

bool stronghold_map_tile_layer_get(
    const StrongholdMapTileLayer *layer,
    uint32_t serialized_index,
    uint32_t *value);

/*
 * Convert the serialized index into its triangular-row coordinates and
 * the screen-tile coordinates used by Sourcehold's 400x400 map translator.
 * screen_x/screen_y range from 0 through 400.
 */
bool stronghold_map_tile_position(
    uint32_t serialized_index,
    StrongholdMapTilePosition *position);

#endif
