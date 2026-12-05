#ifndef STRONGHOLD_RTS_SIMULATION_H
#define STRONGHOLD_RTS_SIMULATION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "build_order_queue.h"
#include "control_groups.h"
#include "map_tiles.h"
#include "rts_input.h"
#include "unit_selection.h"

enum {
    STRONGHOLD_RTS_CELL_WATER = 1u << 0,
    STRONGHOLD_RTS_CELL_OCCUPIED = 1u << 1,
    STRONGHOLD_RTS_CELL_ENEMY_ZONE = 1u << 2,
    STRONGHOLD_RTS_UNIT_ORDER_MAX_CAPACITY = 4096
};

typedef enum {
    STRONGHOLD_RTS_BUILD_UNAVAILABLE = 0,
    STRONGHOLD_RTS_BUILD_OK,
    STRONGHOLD_RTS_BUILD_WATER,
    STRONGHOLD_RTS_BUILD_SLOPE,
    STRONGHOLD_RTS_BUILD_OCCUPIED,
    STRONGHOLD_RTS_BUILD_ENEMY_ZONE,
    STRONGHOLD_RTS_BUILD_OUT_OF_MAP
} StrongholdRtsBuildValidation;

typedef enum {
    STRONGHOLD_RTS_SIM_OK = 0,
    STRONGHOLD_RTS_SIM_INVALID_ARGUMENT,
    STRONGHOLD_RTS_SIM_WRONG_MODE,
    STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND,
    STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_SELECTED,
    STRONGHOLD_RTS_SIM_WORLD_POINT_INVALID,
    STRONGHOLD_RTS_SIM_BUILD_VALIDATION_UNAVAILABLE,
    STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED,
    STRONGHOLD_RTS_SIM_BUILD_QUEUE_FAILURE,
    STRONGHOLD_RTS_SIM_ECONOMY_FAILURE,
    STRONGHOLD_RTS_SIM_ORDER_QUEUE_FULL,
    STRONGHOLD_RTS_SIM_GROUP_NOT_FOUND,
    STRONGHOLD_RTS_SIM_ORDER_QUEUE_INVALID
} StrongholdRtsSimulationStatus;

typedef struct {
    uint8_t terrain_height;
    uint32_t flags;
} StrongholdRtsCellFacts;

typedef struct {
    uint8_t footprint_width;
    uint8_t footprint_height;
    uint8_t rotation;
    uint8_t max_height_delta;
} StrongholdRtsFootprint;

typedef struct {
    StrongholdRtsTemplate template_id;
    StrongholdRtsCategory category;
    uint16_t blueprint_id;
    StrongholdRtsFootprint footprint;
    uint8_t rotation;
    const StrongholdResourceAmount *costs;
    size_t cost_count;
} StrongholdRtsBlueprint;

typedef bool (*StrongholdRtsCellQuery)(
    void *context,
    uint16_t tile_x,
    uint16_t tile_y,
    StrongholdRtsCellFacts *facts);

typedef struct {
    uint16_t tile_x;
    uint16_t tile_y;
    uint32_t serialized_tile;
} StrongholdRtsWorldPoint;

typedef struct {
    uint32_t unit_id;
    uint8_t group_slot;
    StrongholdRtsOrderMode order_mode;
    uint64_t sequence;
    uint32_t target_tile;
} StrongholdRtsUnitOrder;

typedef struct {
    StrongholdRtsUnitOrder *storage;
    size_t capacity;
    size_t count;
    uint64_t next_sequence;
} StrongholdRtsUnitOrderQueue;

typedef struct {
    StrongholdBuildOrderQueue *build_queue;
    StrongholdInventory *inventory;
    const StrongholdRtsBlueprint *blueprints;
    size_t blueprint_count;
    StrongholdRtsCellQuery cell_query;
    void *cell_query_context;
    uint32_t next_build_order_id;
    uint16_t selected_blueprint_id;
    StrongholdControlGroups *control_groups;
    const StrongholdUnitRoster *unit_roster;
    uint8_t player_owner;
    StrongholdRtsUnitOrderQueue *unit_orders;
    uint32_t *selection_scratch;
    size_t selection_scratch_capacity;
} StrongholdRtsSimulation;

typedef struct {
    StrongholdRtsSimulationStatus status;
    StrongholdRtsBuildValidation validation;
    StrongholdBuildQueueStatus build_queue_status;
    StrongholdEconomyStatus economy_status;
    uint32_t order_id;
    uint32_t affected_units;
    uint32_t target_tile;
} StrongholdRtsSimulationResult;

bool stronghold_rts_world_from_focus(
    const StrongholdRtsInputState *input,
    StrongholdRtsWorldPoint *point);

bool stronghold_rts_unit_order_queue_init(
    StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *storage,
    size_t capacity);

bool stronghold_rts_unit_order_queue_pop(
    StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *order);

bool stronghold_rts_simulation_select_blueprint(
    StrongholdRtsSimulation *simulation,
    uint16_t blueprint_id);

StrongholdRtsSimulationResult stronghold_rts_simulation_place_template(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    StrongholdRtsTemplate template_id);

StrongholdRtsSimulationResult stronghold_rts_simulation_issue_group_order(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    StrongholdRtsOrderMode order_mode);

StrongholdRtsSimulationResult stronghold_rts_simulation_dispatch_input(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    const StrongholdRtsInputOutput *input_output);

#endif
