#ifndef STRONGHOLD_RTS_WORLD_H
#define STRONGHOLD_RTS_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "rts_input.h"

enum {
    STRONGHOLD_RTS_WORLD_UNITS_PER_CELL = 32,
    STRONGHOLD_RTS_BUILD_MAX_FOOTPRINT_SIDE = 8
};

typedef enum {
    STRONGHOLD_RTS_BUILD_VALID = 0,
    STRONGHOLD_RTS_BUILD_INVALID_ARGUMENT,
    STRONGHOLD_RTS_BUILD_FOCUS_INACTIVE,
    STRONGHOLD_RTS_BUILD_OUTSIDE_MAP,
    STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN,
    STRONGHOLD_RTS_BUILD_WATER,
    STRONGHOLD_RTS_BUILD_BLOCKED,
    STRONGHOLD_RTS_BUILD_SLOPE,
    STRONGHOLD_RTS_BUILD_OCCUPIED,
    STRONGHOLD_RTS_BUILD_ENEMY_BUILDING,
    STRONGHOLD_RTS_BUILD_ENEMY_TERRITORY,
    STRONGHOLD_RTS_BUILD_UNKNOWN_FLAGS
} StrongholdRtsBuildValidation;

enum {
    STRONGHOLD_RTS_CELL_WATER = 1u << 0,
    STRONGHOLD_RTS_CELL_BLOCKED = 1u << 1,
    STRONGHOLD_RTS_CELL_OCCUPIED = 1u << 2,
    STRONGHOLD_RTS_CELL_ENEMY_BUILDING = 1u << 3,
    STRONGHOLD_RTS_CELL_ENEMY_TERRITORY = 1u << 4,
    STRONGHOLD_RTS_CELL_KNOWN_FLAGS = (1u << 5) - 1u
};

/* Zero values do not prove that the corresponding field was decoded. */
enum {
    STRONGHOLD_RTS_CELL_FACT_TERRAIN_HEIGHT = 1u << 0,
    STRONGHOLD_RTS_CELL_FACT_FLAGS = 1u << 1,
    STRONGHOLD_RTS_CELL_FACT_REQUIRED =
        STRONGHOLD_RTS_CELL_FACT_TERRAIN_HEIGHT |
        STRONGHOLD_RTS_CELL_FACT_FLAGS,
    STRONGHOLD_RTS_CELL_FACT_KNOWN_MASK = STRONGHOLD_RTS_CELL_FACT_REQUIRED
};

typedef struct {
    int32_t world_x;
    int32_t world_y;
    int32_t grid_x;
    int32_t grid_y;
    uint16_t tile_x;
    uint16_t tile_y;
    uint32_t serialized_tile;
    bool valid;
} StrongholdRtsWorldPoint;

typedef struct {
    int32_t screen_x;
    int32_t screen_y;
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
    bool visible;
} StrongholdRtsFocusRect;

typedef struct {
    uint16_t terrain_height;
    uint32_t flags;
    uint32_t known_mask;
} StrongholdRtsCellFacts;

typedef bool (*StrongholdRtsCellQuery)(
    void *context, uint16_t tile_x, uint16_t tile_y,
    StrongholdRtsCellFacts *facts);

typedef struct {
    uint8_t footprint_width;
    uint8_t footprint_height;
    uint8_t rotation; /* 0/2 = authored orientation, 1/3 = quarter turn */
    uint8_t max_height_delta;
} StrongholdRtsBuildFootprint;

bool stronghold_rts_world_from_focus(
    const StrongholdRtsInputState *state,
    StrongholdRtsWorldPoint *point);

/* Convert an on-screen cursor position to the exact Stronghold MAP tile. */
bool stronghold_rts_world_from_screen_for_map_size(
    const StrongholdRtsInputState *state,
    uint16_t map_size,
    int32_t viewport_x, int32_t viewport_y,
    uint32_t viewport_width, uint32_t viewport_height,
    int32_t screen_x, int32_t screen_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    uint32_t zoom_q16,
    StrongholdRtsWorldPoint *point);

bool stronghold_rts_world_from_screen(
    const StrongholdRtsInputState *state,
    int32_t viewport_x, int32_t viewport_y,
    uint32_t viewport_width, uint32_t viewport_height,
    int32_t screen_x, int32_t screen_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    uint32_t zoom_q16,
    StrongholdRtsWorldPoint *point);

bool stronghold_rts_world_from_focus_for_map_size(
    const StrongholdRtsInputState *state,
    uint16_t map_size,
    StrongholdRtsWorldPoint *point);

bool stronghold_rts_focus_project(
    const StrongholdRtsInputState *state,
    int32_t viewport_x, int32_t viewport_y,
    uint32_t viewport_width, uint32_t viewport_height,
    uint16_t half_tile_width, uint16_t half_tile_height,
    uint32_t zoom_q16,
    StrongholdRtsFocusRect *rect);

bool stronghold_rts_focus_project_for_map_size(
    const StrongholdRtsInputState *state,
    uint16_t map_size,
    int32_t viewport_x, int32_t viewport_y,
    uint32_t viewport_width, uint32_t viewport_height,
    uint16_t half_tile_width, uint16_t half_tile_height,
    uint32_t zoom_q16,
    StrongholdRtsFocusRect *rect);

StrongholdRtsBuildValidation stronghold_rts_build_validate(
    const StrongholdRtsWorldPoint *point,
    const StrongholdRtsBuildFootprint *footprint,
    StrongholdRtsCellQuery query,
    void *query_context,
    uint32_t *failed_tile);

StrongholdRtsBuildValidation stronghold_rts_build_validate_for_map_size(
    const StrongholdRtsWorldPoint *point,
    uint16_t map_size,
    const StrongholdRtsBuildFootprint *footprint,
    StrongholdRtsCellQuery query,
    void *query_context,
    uint32_t *failed_tile);

const char *stronghold_rts_build_validation_name(
    StrongholdRtsBuildValidation validation);

#endif
