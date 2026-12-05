#include "rts_simulation.h"

#include <string.h>

enum {
    RTS_TILE_WORLD_UNITS = 32,
    RTS_FIXED_ONE = 65536
};

#define RTS_TILE_FIXED (RTS_TILE_WORLD_UNITS * RTS_FIXED_ONE)

static StrongholdRtsSimulationResult simulation_result(
    StrongholdRtsSimulationStatus status)
{
    StrongholdRtsSimulationResult result = {0};
    result.status = status;
    result.validation = STRONGHOLD_RTS_BUILD_UNAVAILABLE;
    result.build_queue_status = STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT;
    result.economy_status = STRONGHOLD_ECONOMY_OK;
    return result;
}

static bool serialize_tile_xy(uint32_t tile_x, uint32_t tile_y, uint32_t *index)
{
    if (index != NULL)
        *index = 0u;
    if (index == NULL || tile_x >= STRONGHOLD_MAP_TILE_SIDE ||
        tile_y >= STRONGHOLD_MAP_TILE_SIDE)
        return false;

    uint32_t serialized = 0u;
    if (tile_x < 200u) {
        const uint32_t center = 199u - tile_x;
        const uint32_t row_length = 2u * (tile_x + 1u);
        if (tile_y < center || tile_y - center >= row_length)
            return false;
        serialized = tile_x * (tile_x + 1u) + (tile_y - center);
    } else {
        const uint32_t center = tile_x - 200u;
        const uint32_t reversed_row = 399u - tile_x;
        const uint32_t row_length = 2u * (reversed_row + 1u);
        if (tile_y < center || tile_y - center >= row_length)
            return false;
        const uint32_t column = tile_y - center;
        const uint32_t reversed_column = row_length - 1u - column;
        const uint32_t reversed_index =
            reversed_row * (reversed_row + 1u) + reversed_column;
        serialized = (STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u) -
                     reversed_index;
    }
    if (serialized >= STRONGHOLD_MAP_SERIALIZED_TILE_COUNT)
        return false;
    *index = serialized;
    return true;
}

bool stronghold_rts_world_from_focus(
    const StrongholdRtsInputState *input,
    StrongholdRtsWorldPoint *point)
{
    if (point != NULL)
        *point = (StrongholdRtsWorldPoint){0};
    if (input == NULL || point == NULL ||
        input->focus_x_fp < 0 || input->focus_y_fp < 0)
        return false;

    const uint32_t tile_x = (uint32_t)input->focus_x_fp / RTS_TILE_FIXED;
    const uint32_t tile_y = (uint32_t)input->focus_y_fp / RTS_TILE_FIXED;
    uint32_t serialized = 0u;
    if (!serialize_tile_xy(tile_x, tile_y, &serialized))
        return false;

    point->tile_x = (uint16_t)tile_x;
    point->tile_y = (uint16_t)tile_y;
    point->serialized_tile = serialized;
    return true;
}

bool stronghold_rts_unit_order_queue_init(
    StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *storage,
    size_t capacity)
{
    if (queue == NULL)
        return false;
    *queue = (StrongholdRtsUnitOrderQueue){0};
    if (storage == NULL || capacity == 0u ||
        capacity > STRONGHOLD_RTS_UNIT_ORDER_MAX_CAPACITY ||
        capacity > SIZE_MAX / sizeof(*storage))
        return false;
    memset(storage, 0, capacity * sizeof(*storage));
    queue->storage = storage;
    queue->capacity = capacity;
    queue->next_sequence = 1u;
    return true;
}

static bool unit_order_queue_valid(const StrongholdRtsUnitOrderQueue *queue)
{
    if (queue == NULL || queue->storage == NULL || queue->capacity == 0u ||
        queue->capacity > STRONGHOLD_RTS_UNIT_ORDER_MAX_CAPACITY ||
        queue->count > queue->capacity || queue->next_sequence == 0u)
        return false;
    uint64_t previous_sequence = 0u;
    for (size_t i = 0u; i < queue->count; ++i) {
        const StrongholdRtsUnitOrder *order = &queue->storage[i];
        if (order->unit_id == 0u ||
            order->group_slot >= STRONGHOLD_CONTROL_GROUP_COUNT ||
            order->order_mode > STRONGHOLD_RTS_ORDER_ATTACK_CHASE ||
            order->sequence <= previous_sequence ||
            order->sequence >= queue->next_sequence)
            return false;
        previous_sequence = order->sequence;
    }
    return true;
}

bool stronghold_rts_unit_order_queue_pop(
    StrongholdRtsUnitOrderQueue *queue,
    StrongholdRtsUnitOrder *order)
{
    if (order != NULL)
        *order = (StrongholdRtsUnitOrder){0};
    if (!unit_order_queue_valid(queue) || order == NULL || queue->count == 0u)
        return false;

    *order = queue->storage[0];
    --queue->count;
    if (queue->count != 0u) {
        memmove(queue->storage, queue->storage + 1u,
                queue->count * sizeof(queue->storage[0]));
    }
    queue->storage[queue->count] = (StrongholdRtsUnitOrder){0};
    return true;
}

static const StrongholdRtsBlueprint *find_blueprint_id(
    const StrongholdRtsSimulation *simulation,
    uint16_t blueprint_id)
{
    if (simulation == NULL || simulation->blueprints == NULL ||
        simulation->blueprint_count == 0u)
        return NULL;
    for (size_t i = 0u; i < simulation->blueprint_count; ++i) {
        if (simulation->blueprints[i].blueprint_id == blueprint_id)
            return &simulation->blueprints[i];
    }
    return NULL;
}

static const StrongholdRtsBlueprint *find_blueprint_template(
    const StrongholdRtsSimulation *simulation,
    StrongholdRtsTemplate template_id)
{
    if (simulation == NULL || simulation->blueprints == NULL ||
        simulation->blueprint_count == 0u ||
        template_id == STRONGHOLD_RTS_TEMPLATE_NONE)
        return NULL;
    for (size_t i = 0u; i < simulation->blueprint_count; ++i) {
        if (simulation->blueprints[i].template_id == template_id)
            return &simulation->blueprints[i];
    }
    return NULL;
}

bool stronghold_rts_simulation_select_blueprint(
    StrongholdRtsSimulation *simulation,
    uint16_t blueprint_id)
{
    if (simulation == NULL || blueprint_id == 0u ||
        find_blueprint_id(simulation, blueprint_id) == NULL)
        return false;
    simulation->selected_blueprint_id = blueprint_id;
    return true;
}

static StrongholdRtsBuildValidation validate_footprint(
    const StrongholdRtsSimulation *simulation,
    const StrongholdRtsBlueprint *blueprint,
    const StrongholdRtsWorldPoint *origin)
{
    if (simulation->cell_query == NULL ||
        blueprint->footprint.footprint_width == 0u ||
        blueprint->footprint.footprint_height == 0u ||
        blueprint->footprint.rotation > 3u || blueprint->rotation > 3u ||
        blueprint->footprint.rotation != blueprint->rotation)
        return STRONGHOLD_RTS_BUILD_UNAVAILABLE;

    uint32_t width = blueprint->footprint.footprint_width;
    uint32_t height = blueprint->footprint.footprint_height;
    if ((blueprint->rotation & 1u) != 0u) {
        const uint32_t swap = width;
        width = height;
        height = swap;
    }
    if (width > STRONGHOLD_MAP_TILE_SIDE ||
        height > STRONGHOLD_MAP_TILE_SIDE)
        return STRONGHOLD_RTS_BUILD_OUT_OF_MAP;

    bool have_height = false;
    uint8_t minimum_height = UINT8_MAX;
    uint8_t maximum_height = 0u;
    for (uint32_t dy = 0u; dy < height; ++dy) {
        for (uint32_t dx = 0u; dx < width; ++dx) {
            const uint32_t x = (uint32_t)origin->tile_x + dx;
            const uint32_t y = (uint32_t)origin->tile_y + dy;
            uint32_t serialized = 0u;
            if (!serialize_tile_xy(x, y, &serialized))
                return STRONGHOLD_RTS_BUILD_OUT_OF_MAP;
            (void)serialized;

            StrongholdRtsCellFacts facts = {0};
            if (!simulation->cell_query(
                    simulation->cell_query_context,
                    (uint16_t)x, (uint16_t)y, &facts))
                return STRONGHOLD_RTS_BUILD_UNAVAILABLE;
            if ((facts.flags & STRONGHOLD_RTS_CELL_WATER) != 0u)
                return STRONGHOLD_RTS_BUILD_WATER;
            if ((facts.flags & STRONGHOLD_RTS_CELL_OCCUPIED) != 0u)
                return STRONGHOLD_RTS_BUILD_OCCUPIED;
            if ((facts.flags & STRONGHOLD_RTS_CELL_ENEMY_ZONE) != 0u)
                return STRONGHOLD_RTS_BUILD_ENEMY_ZONE;

            if (!have_height) {
                minimum_height = facts.terrain_height;
                maximum_height = facts.terrain_height;
                have_height = true;
            } else {
                if (facts.terrain_height < minimum_height)
                    minimum_height = facts.terrain_height;
                if (facts.terrain_height > maximum_height)
                    maximum_height = facts.terrain_height;
                if ((uint32_t)maximum_height - minimum_height >
                    blueprint->footprint.max_height_delta)
                    return STRONGHOLD_RTS_BUILD_SLOPE;
            }
        }
    }
    return have_height ? STRONGHOLD_RTS_BUILD_OK
                       : STRONGHOLD_RTS_BUILD_UNAVAILABLE;
}

static StrongholdRtsSimulationResult place_blueprint(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    const StrongholdRtsBlueprint *blueprint)
{
    if (simulation == NULL || input == NULL || blueprint == NULL ||
        simulation->build_queue == NULL || simulation->inventory == NULL ||
        blueprint->blueprint_id == 0u ||
        (blueprint->costs == NULL && blueprint->cost_count != 0u) ||
        blueprint->cost_count > STRONGHOLD_ECONOMY_RESOURCE_SLOTS)
        return simulation_result(STRONGHOLD_RTS_SIM_INVALID_ARGUMENT);
    if (input->mode != STRONGHOLD_RTS_BUILD)
        return simulation_result(STRONGHOLD_RTS_SIM_WRONG_MODE);
    if (simulation->next_build_order_id == 0u ||
        simulation->next_build_order_id == UINT32_MAX)
        return simulation_result(STRONGHOLD_RTS_SIM_INVALID_ARGUMENT);

    StrongholdRtsWorldPoint point;
    if (!stronghold_rts_world_from_focus(input, &point))
        return simulation_result(STRONGHOLD_RTS_SIM_WORLD_POINT_INVALID);

    const StrongholdRtsBuildValidation validation =
        validate_footprint(simulation, blueprint, &point);
    if (validation == STRONGHOLD_RTS_BUILD_UNAVAILABLE) {
        StrongholdRtsSimulationResult result =
            simulation_result(STRONGHOLD_RTS_SIM_BUILD_VALIDATION_UNAVAILABLE);
        result.validation = validation;
        return result;
    }
    if (validation != STRONGHOLD_RTS_BUILD_OK) {
        StrongholdRtsSimulationResult result =
            simulation_result(STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED);
        result.validation = validation;
        return result;
    }

    const uint32_t order_id = simulation->next_build_order_id;
    const StrongholdBuildOrderSpec specification = {
        .order_id = order_id,
        .blueprint_id = blueprint->blueprint_id,
        .target_tile = point.serialized_tile,
        .rotation = blueprint->rotation,
        .costs = blueprint->costs,
        .cost_count = blueprint->cost_count
    };
    StrongholdEconomyStatus economy_status = STRONGHOLD_ECONOMY_OK;
    const StrongholdBuildQueueStatus queue_status =
        stronghold_build_queue_enqueue(
            simulation->build_queue, simulation->inventory,
            &specification, &economy_status);
    if (queue_status != STRONGHOLD_BUILD_QUEUE_OK) {
        StrongholdRtsSimulationResult result =
            simulation_result(queue_status == STRONGHOLD_BUILD_QUEUE_ECONOMY_FAILURE
                ? STRONGHOLD_RTS_SIM_ECONOMY_FAILURE
                : STRONGHOLD_RTS_SIM_BUILD_QUEUE_FAILURE);
        result.validation = STRONGHOLD_RTS_BUILD_OK;
        result.build_queue_status = queue_status;
        result.economy_status = economy_status;
        return result;
    }

    ++simulation->next_build_order_id;
    simulation->selected_blueprint_id = blueprint->blueprint_id;
    StrongholdRtsSimulationResult result =
        simulation_result(STRONGHOLD_RTS_SIM_OK);
    result.validation = STRONGHOLD_RTS_BUILD_OK;
    result.build_queue_status = STRONGHOLD_BUILD_QUEUE_OK;
    result.economy_status = STRONGHOLD_ECONOMY_OK;
    result.order_id = order_id;
    result.target_tile = point.serialized_tile;
    return result;
}

StrongholdRtsSimulationResult stronghold_rts_simulation_place_template(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    StrongholdRtsTemplate template_id)
{
    if (input == NULL)
        return simulation_result(STRONGHOLD_RTS_SIM_INVALID_ARGUMENT);
    if (input->mode != STRONGHOLD_RTS_BUILD)
        return simulation_result(STRONGHOLD_RTS_SIM_WRONG_MODE);
    if (simulation == NULL)
        return simulation_result(STRONGHOLD_RTS_SIM_INVALID_ARGUMENT);

    const StrongholdRtsBlueprint *blueprint =
        find_blueprint_template(simulation, template_id);
    if (blueprint == NULL)
        return simulation_result(STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND);
    return place_blueprint(simulation, input, blueprint);
}

static bool unit_roster_valid(const StrongholdUnitRoster *roster)
{
    if (roster == NULL || roster->count > STRONGHOLD_UNIT_ROSTER_MAX_UNITS)
        return false;
    if (roster->count == 0u)
        return true;
    if (roster->ids == NULL || roster->tile_x == NULL ||
        roster->tile_y == NULL || roster->type_ids == NULL ||
        roster->owners == NULL || roster->alive == NULL)
        return false;
    for (size_t i = 0u; i < roster->count; ++i) {
        if (roster->ids[i] == 0u || roster->alive[i] > 1u)
            return false;
        for (size_t j = i + 1u; j < roster->count; ++j) {
            if (roster->ids[i] == roster->ids[j])
                return false;
        }
    }
    return true;
}

static size_t roster_find_unit(
    const StrongholdUnitRoster *roster,
    uint32_t unit_id)
{
    for (size_t i = 0u; i < roster->count; ++i) {
        if (roster->ids[i] == unit_id)
            return i;
    }
    return roster->count;
}

StrongholdRtsSimulationResult stronghold_rts_simulation_issue_group_order(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    StrongholdRtsOrderMode order_mode)
{
    if (simulation == NULL || input == NULL ||
        simulation->control_groups == NULL ||
        simulation->unit_roster == NULL ||
        simulation->unit_orders == NULL ||
        simulation->selection_scratch == NULL ||
        order_mode > STRONGHOLD_RTS_ORDER_ATTACK_CHASE)
        return simulation_result(STRONGHOLD_RTS_SIM_INVALID_ARGUMENT);
    if (input->mode != STRONGHOLD_RTS_COMMAND)
        return simulation_result(STRONGHOLD_RTS_SIM_WRONG_MODE);
    if (!unit_order_queue_valid(simulation->unit_orders) ||
        !unit_roster_valid(simulation->unit_roster))
        return simulation_result(STRONGHOLD_RTS_SIM_ORDER_QUEUE_INVALID);

    const uint32_t *group_ids = NULL;
    size_t group_count = 0u;
    if (!stronghold_control_groups_get(
            simulation->control_groups, input->selected_group,
            &group_ids, &group_count))
        return simulation_result(STRONGHOLD_RTS_SIM_GROUP_NOT_FOUND);
    if (group_count == 0u || group_count > simulation->selection_scratch_capacity ||
        group_ids == NULL)
        return simulation_result(STRONGHOLD_RTS_SIM_GROUP_NOT_FOUND);

    size_t affected = 0u;
    for (size_t i = 0u; i < group_count; ++i) {
        const size_t unit_index =
            roster_find_unit(simulation->unit_roster, group_ids[i]);
        if (unit_index == simulation->unit_roster->count)
            continue;
        if (simulation->unit_roster->alive[unit_index] == 0u ||
            simulation->unit_roster->owners[unit_index] != simulation->player_owner)
            continue;
        simulation->selection_scratch[affected++] = group_ids[i];
    }
    if (affected == 0u)
        return simulation_result(STRONGHOLD_RTS_SIM_GROUP_NOT_FOUND);

    StrongholdRtsWorldPoint target;
    if (!stronghold_rts_world_from_focus(input, &target))
        return simulation_result(STRONGHOLD_RTS_SIM_WORLD_POINT_INVALID);

    StrongholdRtsUnitOrderQueue *const queue = simulation->unit_orders;
    if (affected > queue->capacity - queue->count)
        return simulation_result(STRONGHOLD_RTS_SIM_ORDER_QUEUE_FULL);
    if ((uint64_t)affected > UINT64_MAX - queue->next_sequence)
        return simulation_result(STRONGHOLD_RTS_SIM_ORDER_QUEUE_INVALID);

    for (size_t i = 0u; i < affected; ++i) {
        queue->storage[queue->count + i] = (StrongholdRtsUnitOrder){
            .unit_id = simulation->selection_scratch[i],
            .group_slot = input->selected_group,
            .order_mode = order_mode,
            .sequence = queue->next_sequence + i,
            .target_tile = target.serialized_tile
        };
    }
    queue->count += affected;
    queue->next_sequence += affected;

    StrongholdRtsSimulationResult result =
        simulation_result(STRONGHOLD_RTS_SIM_OK);
    result.affected_units = (uint32_t)affected;
    result.target_tile = target.serialized_tile;
    return result;
}

StrongholdRtsSimulationResult stronghold_rts_simulation_dispatch_input(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input,
    const StrongholdRtsInputOutput *input_output)
{
    if (simulation == NULL || input == NULL || input_output == NULL)
        return simulation_result(STRONGHOLD_RTS_SIM_INVALID_ARGUMENT);

    if (input->mode == STRONGHOLD_RTS_BUILD) {
        if ((input_output->actions & STRONGHOLD_RTS_ACT_AUTO_TEMPLATE) != 0u)
            return stronghold_rts_simulation_place_template(
                simulation, input, input_output->auto_template);
        if ((input_output->actions & STRONGHOLD_RTS_ACT_CONFIRM) != 0u) {
            if (simulation->selected_blueprint_id == 0u)
                return simulation_result(STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_SELECTED);
            const StrongholdRtsBlueprint *blueprint =
                find_blueprint_id(simulation, simulation->selected_blueprint_id);
            if (blueprint == NULL)
                return simulation_result(STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND);
            return place_blueprint(simulation, input, blueprint);
        }
    } else if (input->mode == STRONGHOLD_RTS_COMMAND &&
               (input_output->actions & STRONGHOLD_RTS_ACT_CONFIRM) != 0u) {
        return stronghold_rts_simulation_issue_group_order(
            simulation, input, input_output->confirm_order_mode);
    }
    return simulation_result(STRONGHOLD_RTS_SIM_OK);
}
