#include "rts_simulation.h"

#include "map_tiles.h"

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
        .build_queue = queue,
        .inventory = inventory,
        .blueprints = blueprint,
        .blueprint_count = 1u,
        .cell_query = query_cell,
        .cell_query_context = map,
        .next_build_order_id = 100u
    };
}

static void test_template_placement_reserves_stock(void)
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

    StrongholdRtsInputOutput input_output = {
        .actions = STRONGHOLD_RTS_ACT_AUTO_TEMPLATE,
        .auto_template = STRONGHOLD_RTS_TEMPLATE_FARM
    };
    StrongholdRtsSimulationResult result =
        stronghold_rts_simulation_dispatch_input(
            &simulation, &input, &input_output);
    assert(result.status == STRONGHOLD_RTS_SIM_OK);
    assert(result.order_id == 100u);
    const StrongholdBuildOrder *order =
        stronghold_build_queue_find(&queue, 100u);
    assert(order != NULL && order->blueprint_id == 77u);
    StrongholdRtsWorldPoint placed;
    assert(stronghold_rts_world_from_focus(&input, &placed));
    assert(order->target_tile == placed.serialized_tile);

    uint32_t quantity = 0u, reserved = 0u, available = 0u;
    assert(stronghold_inventory_get(
        &inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(quantity == 40u && reserved == 5u && available == 35u);

    input.category = STRONGHOLD_RTS_FOOD;
    assert(stronghold_rts_simulation_select_blueprint(&simulation, 77u));
    input_output = (StrongholdRtsInputOutput){
        .actions = STRONGHOLD_RTS_ACT_CONFIRM
    };
    result = stronghold_rts_simulation_dispatch_input(
        &simulation, &input, &input_output);
    assert(result.status == STRONGHOLD_RTS_SIM_OK);
    assert(result.order_id == 101u);
    assert(stronghold_build_queue_find(&queue, 101u) != NULL);
    assert(stronghold_inventory_get(
        &inventory, 0u, &quantity, &reserved, &available, NULL));
    assert(reserved == 10u && available == 30u);

    map.reject_x = 200u; map.reject_y = 200u;
    map.reject_flag = STRONGHOLD_RTS_CELL_WATER;
    result = stronghold_rts_simulation_place_template(
        &simulation, &input, STRONGHOLD_RTS_TEMPLATE_FARM);
    assert(result.status == STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED);
    assert(result.validation == STRONGHOLD_RTS_BUILD_WATER);
    assert(simulation.next_build_order_id == 102u);
    assert(stronghold_build_queue_find(&queue, 102u) == NULL);
    assert(stronghold_inventory_get(
        &inventory, 0u, &quantity, &reserved, &available, NULL));
    /* Failed validation is transactional: existing orders/reservations remain. */
    assert(reserved == 10u);
    assert(stronghold_build_queue_find(&queue, 100u) != NULL);
    assert(stronghold_build_queue_find(&queue, 101u) != NULL);

    input.mode = STRONGHOLD_RTS_COMMAND;
    result = stronghold_rts_simulation_place_template(
        &simulation, &input, STRONGHOLD_RTS_TEMPLATE_FARM);
    assert(result.status == STRONGHOLD_RTS_SIM_WRONG_MODE);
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

    const uint32_t single_unit[] = {11u};
    assert(stronghold_control_groups_assign(&groups, 1u, single_unit, 1u));
    queue.next_sequence = UINT64_MAX;
    result = stronghold_rts_simulation_issue_group_order(
        &simulation, &input, STRONGHOLD_RTS_ORDER_MOVE);
    assert(result.status == STRONGHOLD_RTS_SIM_ORDER_QUEUE_INVALID);
    assert(queue.count == 0u);
    assert(queue.next_sequence == UINT64_MAX);
}

static void test_world_tile_serialization_roundtrip(void)
{
    for (uint32_t index = 0u;
         index < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++index) {
        StrongholdMapTilePosition position;
        assert(stronghold_map_tile_position(index, &position));
        StrongholdRtsInputState input;
        stronghold_rts_input_init(
            &input, 0, 0,
            (int32_t)position.tile_x * 32 * 65536,
            (int32_t)position.tile_y * 32 * 65536);
        StrongholdRtsWorldPoint point;
        assert(stronghold_rts_world_from_focus(&input, &point));
        assert(point.serialized_tile == index);
        assert(point.tile_x == position.tile_x);
        assert(point.tile_y == position.tile_y);
    }

    StrongholdRtsInputState outside;
    stronghold_rts_input_init(&outside, 0, 0, -32 * 65536, 0);
    StrongholdRtsWorldPoint point;
    assert(!stronghold_rts_world_from_focus(&outside, &point));
    assert(point.serialized_tile == 0u);
}

static void test_rts_input_template_mapping(void)
{
    StrongholdRtsInputState input;
    stronghold_rts_input_init(&input, 0, 0, 200 * 32 * 65536,
                              200 * 32 * 65536);
    StrongholdRtsPadSample sample = { .buttons = STRONGHOLD_RTS_BUTTON_Y };
    StrongholdRtsInputOutput output;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    assert(input.mode == STRONGHOLD_RTS_BUILD);

    sample.buttons = 0u;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    sample.buttons = STRONGHOLD_RTS_BUTTON_X;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    assert((output.actions & STRONGHOLD_RTS_ACT_AUTO_TEMPLATE) != 0u);
    assert(output.auto_template == STRONGHOLD_RTS_TEMPLATE_TOWER);

    sample.buttons = 0u;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    sample.buttons = STRONGHOLD_RTS_BUTTON_DOWN;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    assert(input.category == STRONGHOLD_RTS_FOOD);
    sample.buttons = 0u;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    sample.buttons = STRONGHOLD_RTS_BUTTON_X;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    assert(output.auto_template == STRONGHOLD_RTS_TEMPLATE_FARM);

    sample.buttons = 0u;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    sample.buttons = STRONGHOLD_RTS_BUTTON_A;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    assert((output.actions & STRONGHOLD_RTS_ACT_CONFIRM) != 0u);
    assert(output.confirm_order_mode == STRONGHOLD_RTS_ORDER_MOVE);

    sample.buttons = 0u;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    sample.right_trigger = 50u;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    assert(input.order_mode == STRONGHOLD_RTS_ORDER_ATTACK_CHASE);
    sample.buttons = STRONGHOLD_RTS_BUTTON_A;
    stronghold_rts_input_update(&input, &sample, 16u, 1000, 1000, &output);
    assert(output.confirm_order_mode == STRONGHOLD_RTS_ORDER_ATTACK_CHASE);
}

static void test_maximum_roster_group_dispatch(void)
{
    enum {
        ROSTER_COUNT = STRONGHOLD_UNIT_ROSTER_MAX_UNITS,
        GROUP_COUNT = STRONGHOLD_CONTROL_GROUP_MAX_UNITS
    };
    uint32_t ids[ROSTER_COUNT];
    uint16_t xs[ROSTER_COUNT], ys[ROSTER_COUNT], types[ROSTER_COUNT];
    uint8_t owners[ROSTER_COUNT], alive[ROSTER_COUNT];
    for (size_t i = 0u; i < ROSTER_COUNT; ++i) {
        ids[i] = (uint32_t)i + 1u;
        xs[i] = 200u; ys[i] = 200u; types[i] = 1u;
        owners[i] = 1u; alive[i] = 1u;
    }
    const StrongholdUnitRoster roster = {
        .ids = ids, .tile_x = xs, .tile_y = ys, .type_ids = types,
        .owners = owners, .alive = alive, .count = ROSTER_COUNT
    };
    uint32_t group_storage[STRONGHOLD_CONTROL_GROUP_COUNT * GROUP_COUNT];
    StrongholdControlGroups groups;
    assert(stronghold_control_groups_init(&groups, group_storage,
        STRONGHOLD_CONTROL_GROUP_COUNT * GROUP_COUNT, GROUP_COUNT));
    assert(stronghold_control_groups_assign(&groups, 0u,
        ids + ROSTER_COUNT - GROUP_COUNT, GROUP_COUNT));

    StrongholdRtsUnitOrder order_storage[GROUP_COUNT];
    StrongholdRtsUnitOrderQueue queue;
    assert(stronghold_rts_unit_order_queue_init(
        &queue, order_storage, GROUP_COUNT));
    uint32_t scratch[GROUP_COUNT];
    StrongholdRtsSimulation simulation = {
        .control_groups = &groups,
        .unit_roster = &roster,
        .player_owner = 1u,
        .unit_orders = &queue,
        .selection_scratch = scratch,
        .selection_scratch_capacity = GROUP_COUNT
    };
    StrongholdRtsInputState input;
    stronghold_rts_input_init(&input, 0, 0,
        200 * 32 * 65536, 200 * 32 * 65536);
    input.mode = STRONGHOLD_RTS_COMMAND;
    input.selected_group = 0u;

    const StrongholdRtsSimulationResult result =
        stronghold_rts_simulation_issue_group_order(
            &simulation, &input, STRONGHOLD_RTS_ORDER_MOVE);
    assert(result.status == STRONGHOLD_RTS_SIM_OK);
    assert(result.affected_units == GROUP_COUNT);
    assert(queue.count == GROUP_COUNT);
    assert(queue.next_sequence == (uint64_t)GROUP_COUNT + 1u);
    assert(order_storage[0].unit_id == ids[ROSTER_COUNT - GROUP_COUNT]);
    assert(order_storage[GROUP_COUNT - 1u].unit_id == ids[ROSTER_COUNT - 1u]);
}

int main(void)
{
    test_template_placement_reserves_stock();
    test_group_orders_are_atomic_and_owner_filtered();
    test_world_tile_serialization_roundtrip();
    test_rts_input_template_mapping();
    test_maximum_roster_group_dispatch();
    puts("RTS simulation build/command bridge tests: PASS");
    return 0;
}
