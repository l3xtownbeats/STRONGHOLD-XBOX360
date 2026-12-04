#ifndef STRONGHOLD_RTS_SIMULATION_H
#define STRONGHOLD_RTS_SIMULATION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "build_order_queue.h"
#include "control_groups.h"
#include "rts_world.h"
#include "unit_selection.h"

enum {
    STRONGHOLD_RTS_UNIT_ORDER_MAX_BATCH = STRONGHOLD_CONTROL_GROUP_MAX_UNITS,
    STRONGHOLD_RTS_UNIT_ORDER_MAX_CAPACITY =
        STRONGHOLD_CONTROL_GROUP_COUNT * STRONGHOLD_CONTROL_GROUP_MAX_UNITS,
    STRONGHOLD_RTS_BUILD_CONFIRM_REQUIRED_US = 300000u,
    STRONGHOLD_RTS_BUILD_CONFIRM_MAX_TICK_US = 16667u
};

typedef struct {
    StrongholdRtsAutoTemplate template_id;
    StrongholdRtsBuildCategory category;
    uint16_t blueprint_id;
    StrongholdRtsBuildFootprint footprint;
    uint8_t rotation;
    const StrongholdResourceAmount *costs;
    size_t cost_count;
} StrongholdRtsBlueprint;

typedef enum {
    STRONGHOLD_RTS_SIM_OK = 0,
    STRONGHOLD_RTS_SIM_INVALID_ARGUMENT,
    STRONGHOLD_RTS_SIM_WRONG_MODE,
    STRONGHOLD_RTS_SIM_WRONG_CATEGORY,
    STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND,
    STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_SELECTED,
    STRONGHOLD_RTS_SIM_FOCUS_INVALID,
    STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED,
    STRONGHOLD_RTS_SIM_BUILD_QUEUE_FAILED,
    STRONGHOLD_RTS_SIM_GROUP_NOT_FOUND,
    STRONGHOLD_RTS_SIM_NO_LIVE_UNITS,
    STRONGHOLD_RTS_SIM_ORDER_QUEUE_FULL,
    STRONGHOLD_RTS_SIM_SEQUENCE_EXHAUSTED,
    STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED,
    STRONGHOLD_RTS_SIM_NO_ACTION
} StrongholdRtsSimulationStatus;

typedef struct {
    StrongholdRtsSimulationStatus status;
    StrongholdRtsBuildValidation validation;
    StrongholdBuildQueueStatus build_queue_status;
    StrongholdEconomyStatus economy_status;
    uint32_t failed_tile;
    uint32_t order_id;
    uint32_t affected_units;
} StrongholdRtsSimulationResult;

typedef struct {
    uint32_t unit_id;
    uint32_t target_tile;
    uint64_t sequence;
    uint8_t group_slot;
    StrongholdRtsOrderMode order_mode;
} StrongholdRtsUnitOrder;

typedef struct {
    StrongholdRtsUnitOrder *slots;
    uint32_t capacity;
    uint32_t head;
    uint32_t count;
    uint64_t next_sequence;
} StrongholdRtsUnitOrderQueue;

typedef struct {
    /* Read from MAP section 1050; zero/unsupported values fail closed. */
    uint16_t map_size;
    StrongholdBuildOrderQueue *build_queue;
    StrongholdInventory *inventory;
    const StrongholdRtsBlueprint *blueprints;
    size_t blueprint_count;
    StrongholdRtsCellQuery cell_query;
    void *cell_query_context;
    uint32_t next_build_order_id;
    uint16_t selected_blueprint_id;
    bool selected_blueprint_valid;

    /* Confirmation is armed only after the same valid preview remains stable. */
    uint32_t build_preview_target_tile;
    uint32_t build_preview_stable_us;
    uint16_t build_preview_blueprint_id;
    uint8_t build_preview_rotation;
    bool build_preview_tracking;
    bool build_confirm_armed;

    const StrongholdControlGroups *control_groups;
    const StrongholdUnitRoster *unit_roster;
    uint8_t player_owner;
    StrongholdRtsUnitOrderQueue *unit_orders;
    uint32_t *selection_scratch;
    size_t selection_scratch_capacity;
} StrongholdRtsSimulation;

bool stronghold_rts_unit_order_queue_init(
    StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *storage,
    uint32_t capacity);

bool stronghold_rts_simulation_select_blueprint(
    StrongholdRtsSimulation *simulation,
    uint16_t blueprint_id);

bool stronghold_rts_simulation_select_template(
    StrongholdRtsSimulation *simulation,
    StrongholdRtsAutoTemplate template_id);

/* Call once per fixed simulation tick while a build preview is active. */
StrongholdRtsSimulationResult stronghold_rts_simulation_update_build_preview(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    uint32_t dt_us);

StrongholdRtsSimulationResult stronghold_rts_simulation_place_blueprint(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input);

/* Dispatches one tick's controller output; A wins over simultaneous X. */
StrongholdRtsSimulationResult stronghold_rts_simulation_dispatch_input(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    const StrongholdRtsInputOutput *output);

StrongholdRtsSimulationResult stronghold_rts_simulation_place_template(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    StrongholdRtsAutoTemplate template_id);

StrongholdRtsSimulationResult stronghold_rts_simulation_issue_group_order(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    StrongholdRtsOrderMode order_mode);

bool stronghold_rts_unit_order_queue_peek(
    const StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *order);
bool stronghold_rts_unit_order_queue_pop(
    StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *order);

const char *stronghold_rts_simulation_status_name(
    StrongholdRtsSimulationStatus status);

#endif
