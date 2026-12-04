#ifndef STRONGHOLD_MAP_TILES_H
#define STRONGHOLD_MAP_TILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_MAP_SERIALIZED_TILE_COUNT = 80400,
    STRONGHOLD_MAP_TILE_SIDE = 400,
    STRONGHOLD_MAP_MIN_SUPPORTED_SIZE = 160,
    STRONGHOLD_MAP_MAX_SUPPORTED_SIZE = 400
};

typedef struct {
    const uint8_t *data;
    size_t byte_count;
    uint32_t element_count;
    uint8_t element_width;
} StrongholdMapTileLayer;

typedef struct {
    uint32_t counts[256];
    uint32_t minimum;
    uint32_t maximum;
    uint32_t unique_count;
    uint32_t zero_count;
} StrongholdMapByteHistogram;

typedef struct {
    uint16_t serialized_row;
    uint16_t serialized_column;
    uint16_t row_length;
    uint16_t tile_x;
    uint16_t tile_y;
    uint16_t lattice_x;
    uint16_t lattice_y;
} StrongholdMapTilePosition;

bool stronghold_map_tile_layer_init(
    const uint8_t *data, size_t byte_count, uint8_t element_width,
    StrongholdMapTileLayer *layer);
bool stronghold_map_tile_layer_get(
    const StrongholdMapTileLayer *layer, uint32_t serialized_index,
    uint32_t *value);

/* Exact 256-bin histogram for a validated one-byte, 80,400-cell MAP layer. */
bool stronghold_map_tile_layer_histogram_u8(
    const StrongholdMapTileLayer *layer,
    StrongholdMapByteHistogram *histogram);

/* Sourcehold map coordinates: row is tile_x; column is shifted to tile_y. */
bool stronghold_map_tile_position(
    uint32_t serialized_index, StrongholdMapTilePosition *position);

/* Inverse of stronghold_map_tile_position for the active 80,400-cell diamond. */
bool stronghold_map_tile_index_from_xy(
    uint16_t tile_x, uint16_t tile_y, uint32_t *serialized_index);

/*
 * Restrict a global 400x400 game-tile coordinate to the centred map window
 * specified by MAP section 1050 (160, 200, 300 or 400). The published
 * Sourcehold map-coordinate model documents that smaller maps use the centre
 * of the common 400x400 game-coordinate domain. The window is intersected
 * with the 80,400-cell serialized diamond; it is not a dense square array.
 */
bool stronghold_map_tile_index_from_xy_for_size(
    uint16_t tile_x, uint16_t tile_y, uint16_t map_size,
    uint32_t *serialized_index);

#endif
