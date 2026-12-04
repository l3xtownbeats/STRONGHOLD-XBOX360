#include "rts_simulation.h"

#include <assert.h>
#include <stdio.h>

typedef struct {
    uint16_t reject_x;
    uint16_t reject_y;
    uint32_t reject_flag;
} MapFixture;

static bool query_cell(void *context, uint16_t x, uint16_t y,
                       StrongholdRtsCellFacts *facts)
{
    MapFixture *map = (MapFixture *)context;
    if (facts == NULL || map == NULL)
        return false;
    *facts = (StrongholdRtsCellFacts){
        .terrain_height = 5u,
        .flags = (x == map->reject_x && y == map->reject_y)
            ? map->reject_flag : 0u
    };
    return true;
}

static void setup_build(
    StrongholdRtsSimulation *simulation,
    StrongholdBuildOrderQueue *queue,
    StrongholdBuildOrder *queue_storage,
    StrongholdInventory *inventory,
    StrongholdRtsBlueprint *blueprint,
    StrongholdResourceAmount *cost,
    MapFixture *map)
{
    uint32_t capacities[STRONGHOLD_ECONOMY_RESOURCE_SLOTS];
    for (size_t i = 0u; i < STRONGHOLD_ECONOMY_RESOURCE_SLOTS; ++i)
        capacities[i] = 100u;
    assert(stronghold_inventory_init(inventory, capacities,
        STRONGHOLD_ECONOMY_RESOURCE_SLOTS) == STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(inventory, 0u, 40u) ==
        STRONGHOLD_ECONOMY_OK);
    assert(stronghold_build_queue_init(queue, queue_storage, 8u) ==
        STRONGHOLD_BUILD_QUEUE_OK);

    *cost = (StrongholdResourceAmount){ .resource_id = 0u, .amount = 5u };
    *blueprint = (StrongholdRtsBlueprint){
        .template_id = STRONGHOLD_RTS_TEMPLATE_FARM,
        .category = STRONGHOLD_RTS_FOOD,
        .blueprint_id = 77u,
        .footprint = { .footprint_width = 1u, .footprint_height = 1u,
                       .rotation = 0u, .max_height_delta = 0u },
        .rotation = 0u,
        .costs = cost,
        .cost_count = 1u
    };
    *map = (MapFixture){ .reject_x = UINT16_MAX, .reject_y = UINT16_MAX };
    *simulation = (StrongholdRtsSimulation){
        .map_size = 400u,
        .build_queue = queue,
        .inventory = inventory,
        .blueprints = blueprint,
        .blueprint_count = 1u,
        .cell_query = query_cell,
        .cell_query_context = map,
        .next_build_order_id = 100u
    };
}

static StrongholdRtsSimulationResult arm_preview(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input)
{
    StrongholdRtsSimulationResult result =
        stronghold_rts_simulation_update_build_preview(simulation, input, 0u);
    for (unsigned i = 0u; i < 18u; ++i) {
        result = stronghold_rts_simulation_update_build_preview(
            simulation, input, 16667u);
    }
    return result;
}

static void stabilize_valid_preview(
    StrongholdRtsSimulation *simulation,
    const StrongholdRtsInputState *input)
{
    StrongholdRtsSimulationResult result =
        stronghold_rts_simulation_update_build_preview(
            simulation, input, 16667u);
    assert(result.status == STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED);
    assert(simulation->build_preview_tracking);
    assert(!simulation->build_confirm_armed);
    assert(simulation->build_preview_stable_us == 0u);

    /* First tick establishes the preview; the next 18 ticks arm 300 ms. */
    for (uint32_t tick = 0u; tick < 18u; ++tick) {
        result = stronghold_rts_simulation_update_build_preview(
            simulation, input, 16667u);
    }
    assert(result.status == STRONGHOLD_RTS_SIM_OK);
    assert(simulation->build_confirm_armed);
    assert(simulation->build_preview_stable_us ==
           STRONGHOLD_RTS_BUILD_CONFIRM_REQUIRED_US);
}

static void test_template_preview_requires_stable_confirmation(void)
{
    StrongholdRtsSimulation simulation;
    StrongholdBuildOrderQueue queue;
    StrongholdBuildOrder queue_storage[8];
    StrongholdInventory inventory;
    StrongholdRtsBlueprint blueprint;
    StrongholdResourceAmount cost;
    MapFixture map;
    setup_build(&simulation, &queue, queue_storage, &inventory,
                &blueprint, &cost, &map);

    StrongholdRtsInputState input;
    stronghold_rts_input_init(&input, 0, 0,
        200 * 32 * 65536, 200 * 32 * 65536);
    input.mode = STRONGHOLD_RTS_BUILD;
    input.category = STRONGHOLD_RTS_FOOD;

    StrongholdRtsInputOutput output = {
        .actions = STRONGHOLD_RTS_ACT_AUTO_TEMPLATE,
        .auto_template = STRONGHOLD_RTS_TEMPLATE_FARM
    };
    StrongholdRtsSimulationResult result =
        stronghold_rts_simulation_dispatch_input(
            &simulation, &input, &output);
    assert(result.status == STRONGHOLD_RTS_SIM_OK);
    assert(simulation.selected_blueprint_valid);
    assert(simulation.selected_blueprint_id == 77u);
    assert(queue.count == 0u);
    assert(simulation.next_build_order_id == 100u);

    /* A on the first preview frame is not enough to queue a building. */
    output = (StrongholdRtsInputOutput){
        .actions = STRONGHOLD_RTS_ACT_CONFIRM
    };
    result = stronghold_rts_simulation_dispatch_input(
        &simulation, &input, &output);
    assert(result.status == STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED);
    assert(queue.count == 0u);

    uint32_t quantity = 0u, reserved = 0u, available = 0u;
    assert(stronghold_inventory_get(
        &inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(quantity == 40u && reserved == 0u && available == 40u);

    stabilize_valid_preview(&simulation, &input);
    result = stronghold_rts_simulation_dispatch_input(
        &simulation, &input, &output);
    assert(result.status == STRONGHOLD_RTS_SIM_OK);
    assert(result.order_id == 100u);
    const StrongholdBuildOrder *order =
        stronghold_build_queue_find(&queue, 100u);
    assert(order != NULL && order->blueprint_id == 77u);
    StrongholdRtsWorldPoint placed;
    assert(stronghold_rts_world_from_focus(&input, &placed));
    assert(order->target_tile == placed.serialized_tile);
    assert(!simulation.build_preview_tracking);
    assert(!simulation.build_confirm_armed);

    assert(stronghold_inventory_get(
        &inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(quantity == 40u && reserved == 5u && available == 35u);

    /* Category drift invalidates the preview and must not spend more stock. */
    input.category = STRONGHOLD_RTS_DEFENCE;
    result = stronghold_rts_simulation_update_build_preview(
        &simulation, &input, 16667u);
    assert(result.status == STRONGHOLD_RTS_SIM_WRONG_CATEGORY);
    assert(!simulation.build_preview_tracking);
    result = stronghold_rts_simulation_dispatch_input(
        &simulation, &input, &output);
    assert(result.status == STRONGHOLD_RTS_SIM_WRONG_CATEGORY);
    assert(simulation.next_build_order_id == 101u);
    assert(stronghold_build_queue_find(&queue, 101u) == NULL);
    assert(stronghold_inventory_get(
        &inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(reserved == 5u && available == 35u);

    /* A blocked/wet tile resets preview and remains unbuildable. */
    input.category = STRONGHOLD_RTS_FOOD;
    map.reject_x = 200u;
    map.reject_y = 200u;
    map.reject_flag = STRONGHOLD_RTS_CELL_WATER;
    result = stronghold_rts_simulation_update_build_preview(
        &simulation, &input, 16667u);
    assert(result.status == STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED);
    assert(result.validation == STRONGHOLD_RTS_BUILD_WATER);
    assert(!simulation.build_confirm_armed);
    result = stronghold_rts_simulation_dispatch_input(
        &simulation, &input, &output);
    assert(result.status == STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED);
    assert(result.validation == STRONGHOLD_RTS_BUILD_WATER);
    assert(simulation.next_build_order_id == 101u);
    assert(stronghold_build_queue_find(&queue, 101u) == NULL);
    assert(stronghold_inventory_get(
        &inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(reserved == 5u && available == 35u);

    input.mode = STRONGHOLD_RTS_COMMAND;
    result = stronghold_rts_simulation_update_build_preview(
        &simulation, &input, 16667u);
    assert(result.status == STRONGHOLD_RTS_SIM_WRONG_MODE);
    assert(!simulation.build_preview_tracking);
    result = stronghold_rts_simulation_place_template(
        &simulation, &input, STRONGHOLD_RTS_TEMPLATE_FARM);
    assert(result.status == STRONGHOLD_RTS_SIM_WRONG_MODE);
}

static void test_build_preview_restarts_on_focus_change(void)
{
    StrongholdRtsSimulation simulation;
    StrongholdBuildOrderQueue queue;
    StrongholdBuildOrder queue_storage[8];
    StrongholdInventory inventory;
    StrongholdRtsBlueprint blueprint;
    StrongholdResourceAmount cost;
    MapFixture map;
    setup_build(&simulation, &queue, queue_storage, &inventory,
                &blueprint, &cost, &map);

    StrongholdRtsInputState input;
    stronghold_rts_input_init(&input, 0, 0,
        200 * 32 * 65536, 200 * 32 * 65536);
    input.mode = STRONGHOLD_RTS_BUILD;
    input.category = STRONGHOLD_RTS_FOOD;
    assert(stronghold_rts_simulation_select_blueprint(&simulation, 77u));

    stabilize_valid_preview(&simulation, &input);
    const uint32_t previous_tile = simulation.build_preview_target_tile;

    input.focus_x_fp = 201 * 32 * 65536;
    StrongholdRtsSimulationResult result =
        stronghold_rts_simulation_update_build_preview(
            &simulation, &input, 16667u);
    assert(result.status == STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED);
    assert(simulation.build_preview_tracking);
    assert(simulation.build_preview_target_tile != previous_tile);
    assert(simulation.build_preview_stable_us == 0u);
    assert(!simulation.build_confirm_armed);

    const StrongholdRtsInputOutput confirm = {
        .actions = STRONGHOLD_RTS_ACT_CONFIRM
    };
    result = stronghold_rts_simulation_dispatch_input(
        &simulation, &input, &confirm);
    assert(result.status == STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED);
    assert(queue.count == 0u && simulation.next_build_order_id == 100u);

    input.mode = STRONGHOLD_RTS_COMMAND;
    result = stronghold_rts_simulation_update_build_preview(
        &simulation, &input, 16667u);
    assert(result.status == STRONGHOLD_RTS_SIM_WRONG_MODE);
    assert(!simulation.build_preview_tracking);
    assert(!simulation.build_confirm_armed);
}

static void test_group_orders_are_atomic_and_owner_filtered(void)
{
    const uint32_t unit_ids[] = {11u, 12u, 13u};
    const uint16_t unit_x[] = {200u, 201u, 202u};
    const uint16_t unit_y[] = {200u, 201u, 202u};
    const uint16_t type_ids[] = {1u, 1u, 2u};
    const uint8_t owners[] = {1u, 1u, 2u};
    const uint8_t alive[] = {1u, 1u, 1u};
    const StrongholdUnitRoster roster = {
        .ids = unit_ids, .tile_x = unit_x, .tile_y = unit_y,
        .type_ids = type_ids, .owners = owners, .alive = alive, .count = 3u
    };

    uint32_t group_storage[STRONGHOLD_CONTROL_GROUP_COUNT * 4u];
    StrongholdControlGroups groups;
    assert(stronghold_control_groups_init(
        &groups, group_storage, STRONGHOLD_CONTROL_GROUP_COUNT * 4u, 4u));
    assert(stronghold_control_groups_assign(
        &groups, 0u, unit_ids, 3u));

    StrongholdRtsUnitOrder small_storage[1];
    StrongholdRtsUnitOrderQueue small_queue;
    assert(stronghold_rts_unit_order_queue_init(
        &small_queue, small_storage, 1u));
    uint32_t scratch[4];
    StrongholdRtsSimulation simulation = {
        .map_size = 400u,
        .control_groups = &groups,
        .unit_roster = &roster,
        .player_owner = 1u,
        .unit_orders = &small_queue,
        .selection_scratch = scratch,
        .selection_scratch_capacity = 4u
    };
    StrongholdRtsInputState input;
    stronghold_rts_input_init(&input, 0, 0,
        200 * 32 * 65536, 200 * 32 * 65536);
    input.mode = STRONGHOLD_RTS_COMMAND;
    input.selected_group = 0u;

    StrongholdRtsInputOutput command_output = {
        .actions = STRONGHOLD_RTS_ACT_CONFIRM |
                   STRONGHOLD_RTS_ACT_AUTO_TEMPLATE,
        .auto_template = STRONGHOLD_RTS_TEMPLATE_FARM,
        .confirm_order_mode = STRONGHOLD_RTS_ORDER_ATTACK_CHASE
    };
    StrongholdRtsSimulationResult result =
        stronghold_rts_simulation_dispatch_input(
            &simulation, &input, &command_output);
    assert(result.status == STRONGHOLD_RTS_SIM_ORDER_QUEUE_FULL);
    assert(small_queue.count == 0u); /* failed batch writes nothing */

    StrongholdRtsUnitOrder storage[4];
    StrongholdRtsUnitOrderQueue queue;
    assert(stronghold_rts_unit_order_queue_init(&queue, storage, 4u));
    simulation.unit_orders = &queue;
    command_output.confirm_order_mode = STRONGHOLD_RTS_ORDER_PATROL_HOLD;
    result = stronghold_rts_simulation_dispatch_input(
        &simulation, &input, &command_output);
    assert(result.status == STRONGHOLD_RTS_SIM_OK);
    assert(result.affected_units == 2u && queue.count == 2u);

    StrongholdRtsUnitOrder order;
    assert(stronghold_rts_unit_order_queue_pop(&queue, &order));
    assert(order.unit_id == 11u && order.group_slot == 0u);
    assert(order.order_mode == STRONGHOLD_RTS_ORDER_PATROL_HOLD);
    assert(order.sequence == 1u);
    assert(stronghold_rts_unit_order_queue_pop(&queue, &order));
    assert(order.unit_id == 12u && order.sequence == 2u);
    assert(!stronghold_rts_unit_order_queue_pop(&queue, &order));

    input.selected_group = 1u;
    result = stronghold_rts_simulation_issue_group_order(
        &simulation, &input, STRONGHOLD_RTS_ORDER_MOVE);
    assert(result.status == STRONGHOLD_RTS_SIM_GROUP_NOT_FOUND);
}

static void test_small_map_bounds_gate_build_and_group_orders(void)
{
    StrongholdRtsSimulation simulation;
    StrongholdBuildOrderQueue queue;
    StrongholdBuildOrder queue_storage[8];
    StrongholdInventory inventory;
    StrongholdRtsBlueprint blueprint;
    StrongholdResourceAmount cost;
    MapFixture map;
    setup_build(&simulation, &queue, queue_storage, &inventory,
                &blueprint, &cost, &map);
    simulation.map_size = 200u;

    StrongholdRtsInputState input;
    stronghold_rts_input_init(&input, 0, 0,
        200 * 32 * 65536, 200 * 32 * 65536);
    input.mode = STRONGHOLD_RTS_BUILD;
    input.category = STRONGHOLD_RTS_FOOD;
    assert(stronghold_rts_simulation_select_blueprint(&simulation, 77u));
    stabilize_valid_preview(&simulation, &input);

    StrongholdRtsInputOutput confirm = {
        .actions = STRONGHOLD_RTS_ACT_CONFIRM
    };
    StrongholdRtsSimulationResult result =
        stronghold_rts_simulation_dispatch_input(
            &simulation, &input, &confirm);
    assert(result.status == STRONGHOLD_RTS_SIM_OK);
    assert(result.order_id == 100u);
    assert(stronghold_build_queue_find(&queue, 100u) != NULL);

    /* A focus inside the global 400-square but outside this mission's
     * candidate 200-square must not arm or enqueue another building. */
    stronghold_rts_input_init(&input, 0, 0,
        99 * 32 * 65536, 200 * 32 * 65536);
    input.mode = STRONGHOLD_RTS_BUILD;
    input.category = STRONGHOLD_RTS_FOOD;
    result = stronghold_rts_simulation_update_build_preview(
        &simulation, &input, 16667u);
    assert(result.status == STRONGHOLD_RTS_SIM_FOCUS_INVALID);
    assert(!simulation.build_preview_tracking);
    result = stronghold_rts_simulation_dispatch_input(
        &simulation, &input, &confirm);
    assert(result.status == STRONGHOLD_RTS_SIM_FOCUS_INVALID);
    assert(simulation.next_build_order_id == 101u);
    assert(stronghold_build_queue_find(&queue, 101u) == NULL);

    simulation.map_size = 0u;
    result = stronghold_rts_simulation_update_build_preview(
        &simulation, &input, 16667u);
    assert(result.status == STRONGHOLD_RTS_SIM_INVALID_ARGUMENT);
    assert(!simulation.build_preview_tracking);
    result = stronghold_rts_simulation_dispatch_input(
        &simulation, &input, &confirm);
    assert(result.status == STRONGHOLD_RTS_SIM_INVALID_ARGUMENT);
    assert(simulation.next_build_order_id == 101u);
    assert(stronghold_build_queue_find(&queue, 101u) == NULL);
}

int main(void)
{
    test_template_placement_reserves_stock();
    test_small_map_bounds_gate_build_and_group_orders();
    test_build_preview_requires_300ms_and_explicit_confirm();
    test_group_orders_are_atomic_and_owner_filtered();
    puts("RTS simulation build/command bridge tests: PASS");
    return 0;
}
