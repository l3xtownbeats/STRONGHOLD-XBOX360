#include "rts_simulation.h"

#include <limits.h>
#include <string.h>

static StrongholdRtsSimulationResult result_init(void)
{
    return (StrongholdRtsSimulationResult){
        .status = STRONGHOLD_RTS_SIM_INVALID_ARGUMENT,
        .validation = STRONGHOLD_RTS_BUILD_INVALID_ARGUMENT,
        .build_queue_status = STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT,
        .economy_status = STRONGHOLD_ECONOMY_INVALID_ARGUMENT,
        .failed_tile = UINT32_MAX
    };
}

static void reset_build_preview(StrongholdRtsSimulation *simulation)
{
    if (simulation == NULL)
        return;
    simulation->build_preview_target_tile = UINT32_MAX;
    simulation->build_preview_stable_us = 0u;
    simulation->build_preview_blueprint_id = 0u;
    simulation->build_preview_rotation = 0u;
    simulation->build_preview_tracking = false;
    simulation->build_confirm_armed = false;
}

static const StrongholdRtsBlueprint *find_blueprint(
    const StrongholdRtsSimulation *simulation,
    uint16_t blueprint_id)
{
    if (simulation == NULL || simulation->blueprints == NULL)
        return NULL;
    for (size_t i = 0u; i < simulation->blueprint_count; ++i) {
        if (simulation->blueprints[i].blueprint_id == blueprint_id)
            return &simulation->blueprints[i];
    }
    return NULL;
}

static bool blueprint_valid(const StrongholdRtsBlueprint *blueprint)
{
    if (blueprint == NULL || blueprint->blueprint_id == 0u)
        return false;
    if ((blueprint->template_id == STRONGHOLD_RTS_TEMPLATE_TOWER &&
         blueprint->category != STRONGHOLD_RTS_DEFENCE) ||
        (blueprint->template_id == STRONGHOLD_RTS_TEMPLATE_FARM &&
         blueprint->category != STRONGHOLD_RTS_FOOD) ||
        (blueprint->template_id == STRONGHOLD_RTS_TEMPLATE_BARRACKS &&
         blueprint->category != STRONGHOLD_RTS_TROOPS))
        return false;
    return
        blueprint->category >= STRONGHOLD_RTS_DEFENCE &&
        blueprint->category <= STRONGHOLD_RTS_SUPPORT &&
        blueprint->footprint.footprint_width != 0u &&
        blueprint->footprint.footprint_height != 0u &&
        blueprint->footprint.footprint_width <=
            STRONGHOLD_RTS_BUILD_MAX_FOOTPRINT_SIDE &&
        blueprint->footprint.footprint_height <=
            STRONGHOLD_RTS_BUILD_MAX_FOOTPRINT_SIDE &&
        blueprint->rotation <= 3u &&
        blueprint->footprint.rotation == blueprint->rotation &&
        (blueprint->costs != NULL || blueprint->cost_count == 0u) &&
        blueprint->cost_count <= STRONGHOLD_ECONOMY_RESOURCE_SLOTS;
}

bool stronghold_rts_unit_order_queue_init(
    StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *storage,
    uint32_t capacity)
{
    if (queue == NULL || storage == NULL || capacity == 0u ||
        capacity > STRONGHOLD_RTS_UNIT_ORDER_MAX_CAPACITY)
        return false;
    memset(storage, 0, (size_t)capacity * sizeof(*storage));
    *queue = (StrongholdRtsUnitOrderQueue){
        .slots = storage,
        .capacity = capacity,
        .head = 0u,
        .count = 0u,
        .next_sequence = 1u
    };
    return true;
}

bool stronghold_rts_simulation_select_blueprint(
    StrongholdRtsSimulation *simulation,
    uint16_t blueprint_id)
{
    if (simulation == NULL)
        return false;
    const StrongholdRtsBlueprint *blueprint =
        find_blueprint(simulation, blueprint_id);
    if (!blueprint_valid(blueprint))
        return false;
    if (!simulation->selected_blueprint_valid ||
        simulation->selected_blueprint_id != blueprint_id)
        reset_build_preview(simulation);
    simulation->selected_blueprint_id = blueprint_id;
    simulation->selected_blueprint_valid = true;
    return true;
}

bool stronghold_rts_simulation_select_template(
    StrongholdRtsSimulation *simulation,
    StrongholdRtsAutoTemplate template_id)
{
    if (simulation == NULL || simulation->blueprints == NULL ||
        simulation->blueprint_count == 0u ||
        template_id == STRONGHOLD_RTS_TEMPLATE_NONE)
        return false;

    const StrongholdRtsBlueprint *match = NULL;
    for (size_t i = 0u; i < simulation->blueprint_count; ++i) {
        const StrongholdRtsBlueprint *candidate = &simulation->blueprints[i];
        if (candidate->template_id == template_id) {
            if (match != NULL)
                return false;
            match = candidate;
        }
    }
    if (!blueprint_valid(match))
        return false;
    return stronghold_rts_simulation_select_blueprint(
        simulation, match->blueprint_id);
}

StrongholdRtsSimulationResult stronghold_rts_simulation_update_build_preview(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    uint32_t dt_us)
{
    StrongholdRtsSimulationResult result = result_init();
    if (simulation == NULL || input == NULL ||
        simulation->map_size == 0u ||
        simulation->build_queue == NULL || simulation->inventory == NULL ||
        simulation->cell_query == NULL) {
        reset_build_preview(simulation);
        return result;
    }
    if (input->mode != STRONGHOLD_RTS_BUILD) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_WRONG_MODE;
        return result;
    }
    if (!simulation->selected_blueprint_valid) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_SELECTED;
        return result;
    }

    const StrongholdRtsBlueprint *blueprint =
        find_blueprint(simulation, simulation->selected_blueprint_id);
    if (!blueprint_valid(blueprint)) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND;
        return result;
    }
    if (blueprint->category != input->category) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_WRONG_CATEGORY;
        return result;
    }
    if (simulation->next_build_order_id == 0u ||
        simulation->next_build_order_id == UINT32_MAX) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_SEQUENCE_EXHAUSTED;
        return result;
    }

    StrongholdRtsWorldPoint point;
    if (!stronghold_rts_world_from_focus_for_map_size(
            input, simulation->map_size, &point)) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_FOCUS_INVALID;
        result.validation = STRONGHOLD_RTS_BUILD_OUTSIDE_MAP;
        return result;
    }

    result.validation = stronghold_rts_build_validate_for_map_size(
        &point, simulation->map_size, &blueprint->footprint,
        simulation->cell_query, simulation->cell_query_context,
        &result.failed_tile);
    if (result.validation != STRONGHOLD_RTS_BUILD_VALID) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED;
        return result;
    }

    const bool same_preview =
        simulation->build_preview_tracking &&
        simulation->build_preview_target_tile == point.serialized_tile &&
        simulation->build_preview_blueprint_id == blueprint->blueprint_id &&
        simulation->build_preview_rotation == blueprint->rotation;
    if (!same_preview) {
        simulation->build_preview_tracking = true;
        simulation->build_preview_target_tile = point.serialized_tile;
        simulation->build_preview_blueprint_id = blueprint->blueprint_id;
        simulation->build_preview_rotation = blueprint->rotation;
        simulation->build_preview_stable_us = 0u;
        simulation->build_confirm_armed = false;
    } else if (!simulation->build_confirm_armed) {
        if (simulation->build_preview_stable_us >=
            STRONGHOLD_RTS_BUILD_CONFIRM_REQUIRED_US) {
            simulation->build_preview_stable_us =
                STRONGHOLD_RTS_BUILD_CONFIRM_REQUIRED_US;
            simulation->build_confirm_armed = true;
        } else {
            const uint32_t tick_us =
                dt_us > STRONGHOLD_RTS_BUILD_CONFIRM_MAX_TICK_US
                    ? STRONGHOLD_RTS_BUILD_CONFIRM_MAX_TICK_US : dt_us;
            const uint32_t remaining =
                STRONGHOLD_RTS_BUILD_CONFIRM_REQUIRED_US -
                simulation->build_preview_stable_us;
            simulation->build_preview_stable_us +=
                tick_us > remaining ? remaining : tick_us;
            if (simulation->build_preview_stable_us >=
                STRONGHOLD_RTS_BUILD_CONFIRM_REQUIRED_US)
                simulation->build_confirm_armed = true;
        }
    }

    result.status = simulation->build_confirm_armed
        ? STRONGHOLD_RTS_SIM_OK
        : STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED;
    return result;
}

static StrongholdRtsSimulationResult place(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    const StrongholdRtsBlueprint *blueprint)
{
    StrongholdRtsSimulationResult result = result_init();
    if (simulation == NULL || input == NULL ||
        simulation->map_size == 0u ||
        simulation->build_queue == NULL || simulation->inventory == NULL ||
        simulation->cell_query == NULL || !blueprint_valid(blueprint))
        return result;
    if (input->mode != STRONGHOLD_RTS_BUILD) {
        result.status = STRONGHOLD_RTS_SIM_WRONG_MODE;
        return result;
    }
    if (blueprint->category != input->category) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_WRONG_CATEGORY;
        return result;
    }

    StrongholdRtsWorldPoint point;
    if (!stronghold_rts_world_from_focus_for_map_size(
            input, simulation->map_size, &point)) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_FOCUS_INVALID;
        result.validation = STRONGHOLD_RTS_BUILD_OUTSIDE_MAP;
        return result;
    }

    result.validation = stronghold_rts_build_validate_for_map_size(
        &point, simulation->map_size, &blueprint->footprint,
        simulation->cell_query,
        simulation->cell_query_context, &result.failed_tile);
    if (result.validation != STRONGHOLD_RTS_BUILD_VALID) {
        reset_build_preview(simulation);
        result.status = STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED;
        return result;
    }

    if (!simulation->build_confirm_armed ||
        !simulation->build_preview_tracking ||
        simulation->build_preview_target_tile != point.serialized_tile ||
        simulation->build_preview_blueprint_id != blueprint->blueprint_id ||
        simulation->build_preview_rotation != blueprint->rotation) {
        result.status = STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED;
        return result;
    }

    if (simulation->next_build_order_id == 0u ||
        simulation->next_build_order_id == UINT32_MAX) {
        result.status = STRONGHOLD_RTS_SIM_SEQUENCE_EXHAUSTED;
        return result;
    }

    const StrongholdBuildOrderSpec spec = {
        .order_id = simulation->next_build_order_id,
        .blueprint_id = blueprint->blueprint_id,
        .target_tile = point.serialized_tile,
        .rotation = blueprint->rotation,
        .costs = blueprint->costs,
        .cost_count = blueprint->cost_count
    };
    result.build_queue_status = stronghold_build_queue_enqueue(
        simulation->build_queue, simulation->inventory, &spec,
        &result.economy_status);
    if (result.build_queue_status != STRONGHOLD_BUILD_QUEUE_OK) {
        result.status = STRONGHOLD_RTS_SIM_BUILD_QUEUE_FAILED;
        return result;
    }

    result.order_id = simulation->next_build_order_id;
    ++simulation->next_build_order_id;
    reset_build_preview(simulation);
    result.status = STRONGHOLD_RTS_SIM_OK;
    return result;
}

StrongholdRtsSimulationResult stronghold_rts_simulation_place_blueprint(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input)
{
    if (simulation == NULL || !simulation->selected_blueprint_valid) {
        StrongholdRtsSimulationResult result = result_init();
        result.status = STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_SELECTED;
        return result;
    }
    const StrongholdRtsBlueprint *blueprint =
        find_blueprint(simulation, simulation->selected_blueprint_id);
    if (!blueprint_valid(blueprint) || input == NULL) {
        StrongholdRtsSimulationResult result = result_init();
        result.status = STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND;
        return result;
    }
    return place(simulation, input, blueprint);
}

StrongholdRtsSimulationResult stronghold_rts_simulation_dispatch_input(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    const StrongholdRtsInputOutput *output)
{
    StrongholdRtsSimulationResult result = result_init();
    if (simulation == NULL || input == NULL || output == NULL)
        return result;

    if ((output->actions & STRONGHOLD_RTS_ACT_CANCEL) != 0u) {
        result.status = STRONGHOLD_RTS_SIM_NO_ACTION;
        return result;
    }
    if ((output->actions & STRONGHOLD_RTS_ACT_CONFIRM) != 0u) {
        if (input->mode == STRONGHOLD_RTS_BUILD)
            return stronghold_rts_simulation_place_blueprint(
                simulation, input);
        if (input->mode == STRONGHOLD_RTS_COMMAND)
            return stronghold_rts_simulation_issue_group_order(
                simulation, input, output->confirm_order_mode);
    }
    if ((output->actions & STRONGHOLD_RTS_ACT_AUTO_TEMPLATE) != 0u &&
        input->mode == STRONGHOLD_RTS_BUILD) {
        if (!stronghold_rts_simulation_select_template(
                simulation, output->auto_template)) {
            result.status = STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND;
            return result;
        }
        /* X selects the preview only. A remains the explicit build commit. */
        result.status = STRONGHOLD_RTS_SIM_OK;
        return result;
    }

    result.status = STRONGHOLD_RTS_SIM_NO_ACTION;
    return result;
}

StrongholdRtsSimulationResult stronghold_rts_simulation_place_template(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    StrongholdRtsAutoTemplate template_id)
{
    if (simulation == NULL || simulation->blueprints == NULL ||
        simulation->blueprint_count == 0u) {
        StrongholdRtsSimulationResult result = result_init();
        result.status = STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND;
        return result;
    }
    if (template_id == STRONGHOLD_RTS_TEMPLATE_NONE) {
        StrongholdRtsSimulationResult result = result_init();
        result.status = STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND;
        return result;
    }
    const StrongholdRtsBlueprint *match = NULL;
    for (size_t i = 0u; i < simulation->blueprint_count; ++i) {
        const StrongholdRtsBlueprint *candidate = &simulation->blueprints[i];
        if (candidate->template_id == template_id) {
            if (match != NULL) {
                StrongholdRtsSimulationResult result = result_init();
                result.status = STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND;
                return result;
            }
            match = candidate;
        }
    }
    if (!blueprint_valid(match)) {
        StrongholdRtsSimulationResult result = result_init();
        result.status = STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND;
        return result;
    }
    return place(simulation, input, match);
}

StrongholdRtsSimulationResult stronghold_rts_simulation_issue_group_order(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    StrongholdRtsOrderMode order_mode)
{
    StrongholdRtsSimulationResult result = result_init();
    if (simulation == NULL || input == NULL ||
        simulation->map_size == 0u ||
        simulation->control_groups == NULL ||
        simulation->unit_roster == NULL ||
        simulation->unit_orders == NULL ||
        simulation->selection_scratch == NULL)
        return result;
    if (input->mode != STRONGHOLD_RTS_COMMAND) {
        result.status = STRONGHOLD_RTS_SIM_WRONG_MODE;
        return result;
    }
    if (order_mode != STRONGHOLD_RTS_ORDER_MOVE &&
        order_mode != STRONGHOLD_RTS_ORDER_PATROL_HOLD &&
        order_mode != STRONGHOLD_RTS_ORDER_ATTACK_CHASE)
        return result;

    StrongholdRtsWorldPoint point;
    if (!stronghold_rts_world_from_focus_for_map_size(
            input, simulation->map_size, &point)) {
        result.status = STRONGHOLD_RTS_SIM_FOCUS_INVALID;
        return result;
    }

    StrongholdRtsUnitSelection selection = {
        .ids = simulation->selection_scratch,
        .capacity = simulation->selection_scratch_capacity,
        .count = 0u
    };
    if (!stronghold_unit_selection_select_group(
            &selection, simulation->control_groups,
            simulation->unit_roster, input->selected_group,
            simulation->player_owner)) {
        result.status = STRONGHOLD_RTS_SIM_GROUP_NOT_FOUND;
        return result;
    }
    if (selection.count == 0u) {
        result.status = STRONGHOLD_RTS_SIM_NO_LIVE_UNITS;
        return result;
    }

    StrongholdRtsUnitOrderQueue *queue = simulation->unit_orders;
    if (queue->slots == NULL || queue->capacity == 0u ||
        queue->capacity > STRONGHOLD_RTS_UNIT_ORDER_MAX_CAPACITY ||
        queue->head >= queue->capacity || queue->count > queue->capacity) {
        result.status = STRONGHOLD_RTS_SIM_INVALID_ARGUMENT;
        return result;
    }
    if (selection.count > (size_t)(queue->capacity - queue->count)) {
        result.status = STRONGHOLD_RTS_SIM_ORDER_QUEUE_FULL;
        return result;
    }
    if (queue->next_sequence == 0u ||
        selection.count > (size_t)(UINT64_MAX - queue->next_sequence)) {
        result.status = STRONGHOLD_RTS_SIM_SEQUENCE_EXHAUSTED;
        return result;
    }

    for (size_t i = 0u; i < selection.count; ++i) {
        uint32_t tail = queue->head + queue->count;
        if (tail >= queue->capacity)
            tail -= queue->capacity;
        queue->slots[tail] = (StrongholdRtsUnitOrder){
            .unit_id = selection.ids[i],
            .target_tile = point.serialized_tile,
            .sequence = queue->next_sequence++,
            .group_slot = input->selected_group,
            .order_mode = order_mode
        };
        ++queue->count;
    }

    result.status = STRONGHOLD_RTS_SIM_OK;
    result.affected_units = (uint32_t)selection.count;
    return result;
}


bool stronghold_rts_unit_order_queue_peek(
    const StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *order)
{
    if (queue == NULL || order == NULL || queue->slots == NULL ||
        queue->capacity == 0u || queue->head >= queue->capacity ||
        queue->count == 0u || queue->count > queue->capacity)
        return false;
    *order = queue->slots[queue->head];
    return true;
}

bool stronghold_rts_unit_order_queue_pop(
    StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *order)
{
    if (queue == NULL || order == NULL || queue->slots == NULL ||
        queue->capacity == 0u || queue->head >= queue->capacity ||
        queue->count == 0u || queue->count > queue->capacity)
        return false;
    *order = queue->slots[queue->head];
    queue->slots[queue->head] = (StrongholdRtsUnitOrder){0};
    queue->head = queue->head == queue->capacity - 1u
        ? 0u : queue->head + 1u;
    --queue->count;
    return true;
}

const char *stronghold_rts_simulation_status_name(
    StrongholdRtsSimulationStatus status)
{
    switch (status) {
    case STRONGHOLD_RTS_SIM_OK: return "ok";
    case STRONGHOLD_RTS_SIM_INVALID_ARGUMENT: return "invalid_argument";
    case STRONGHOLD_RTS_SIM_WRONG_MODE: return "wrong_mode";
    case STRONGHOLD_RTS_SIM_WRONG_CATEGORY: return "wrong_category";
    case STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND: return "blueprint_not_found";
    case STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_SELECTED: return "blueprint_not_selected";
    case STRONGHOLD_RTS_SIM_FOCUS_INVALID: return "focus_invalid";
    case STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED: return "build_validation_failed";
    case STRONGHOLD_RTS_SIM_BUILD_QUEUE_FAILED: return "build_queue_failed";
    case STRONGHOLD_RTS_SIM_GROUP_NOT_FOUND: return "group_not_found";
    case STRONGHOLD_RTS_SIM_NO_LIVE_UNITS: return "no_live_units";
    case STRONGHOLD_RTS_SIM_ORDER_QUEUE_FULL: return "order_queue_full";
    case STRONGHOLD_RTS_SIM_SEQUENCE_EXHAUSTED: return "sequence_exhausted";
    case STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED: return "confirm_not_armed";
    case STRONGHOLD_RTS_SIM_NO_ACTION: return "no_action";
    default: return "unknown_status";
    }
}
