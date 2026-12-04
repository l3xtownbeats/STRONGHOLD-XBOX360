#include "construction_sim.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

enum { WOOD = 0u, STONE = 1u };

static StrongholdConstructionWorld make_world(void)
{
    const uint32_t capacities[STRONGHOLD_ECONOMY_RESOURCE_SLOTS] = {
        [WOOD] = 100u, [STONE] = 50u
    };
    StrongholdConstructionWorld world;
    assert(stronghold_construction_init(
        &world, capacities, STRONGHOLD_ECONOMY_RESOURCE_SLOTS,
        2u, 3u) == STRONGHOLD_CONSTRUCTION_OK);
    assert(stronghold_inventory_add(
        &world.inventory, WOOD, 40u) == STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(
        &world.inventory, STONE, 20u) == STRONGHOLD_ECONOMY_OK);
    return world;
}

static void test_reserve_build_progress_and_commit(void)
{
    StrongholdConstructionWorld world = make_world();
    const StrongholdResourceAmount costs[] = {
        { WOOD, 10u }, { STONE, 5u }
    };
    const StrongholdConstructionSpec spec = {
        .order_id = 1u, .blueprint_id = 17u, .target_tile = 100u,
        .rotation = 2u, .costs = costs, .cost_count = 2u,
        .required_work = 12u
    };
    StrongholdEconomyStatus economy = STRONGHOLD_ECONOMY_INVALID_STATE;
    assert(stronghold_construction_enqueue(&world, &spec, &economy) ==
           STRONGHOLD_CONSTRUCTION_OK);
    assert(economy == STRONGHOLD_ECONOMY_OK);
    assert(world.inventory.quantity[WOOD] == 40u);
    assert(world.inventory.reserved[WOOD] == 10u);
    assert(world.inventory.reserved[STONE] == 5u);

    assert(stronghold_construction_tick(&world) == STRONGHOLD_CONSTRUCTION_OK);
    assert(world.active_order_id == 1u);
    assert(world.active_work_done == 0u);
    assert(stronghold_construction_tick(&world) == STRONGHOLD_CONSTRUCTION_OK);
    assert(world.active_work_done == 6u);
    assert(stronghold_construction_tick(&world) == STRONGHOLD_CONSTRUCTION_OK);
    assert(world.building_count == 1u);
    assert(world.active_order_id == 0u);
    assert(world.inventory.quantity[WOOD] == 30u);
    assert(world.inventory.quantity[STONE] == 15u);
    assert(world.inventory.reserved[WOOD] == 0u);
    assert(world.inventory.reserved[STONE] == 0u);

    const StrongholdCompletedBuilding *building =
        stronghold_construction_find_building(&world, 1u);
    assert(building != NULL);
    assert(building->blueprint_id == 17u);
    assert(building->target_tile == 100u);
    assert(building->rotation == 2u);
    assert(building->work_required == 12u);
    assert(stronghold_construction_validate(&world));
}

static void test_queue_reservation_and_tile_exclusion(void)
{
    StrongholdConstructionWorld world = make_world();
    const StrongholdResourceAmount costs[] = {{ WOOD, 7u }};
    const StrongholdConstructionSpec first = {
        .order_id = 10u, .blueprint_id = 1u, .target_tile = 500u,
        .costs = costs, .cost_count = 1u, .required_work = 20u
    };
    const StrongholdConstructionSpec duplicate_tile = {
        .order_id = 11u, .blueprint_id = 2u, .target_tile = 500u,
        .costs = costs, .cost_count = 1u, .required_work = 20u
    };
    StrongholdEconomyStatus economy;
    assert(stronghold_construction_enqueue(&world, &first, &economy) ==
           STRONGHOLD_CONSTRUCTION_OK);
    assert(stronghold_construction_enqueue(
        &world, &duplicate_tile, &economy) ==
        STRONGHOLD_CONSTRUCTION_OCCUPIED_TILE);
    assert(world.inventory.reserved[WOOD] == 7u);
    assert(stronghold_construction_cancel(&world, 10u, &economy) ==
           STRONGHOLD_CONSTRUCTION_OK);
    assert(world.inventory.reserved[WOOD] == 0u);
    assert(stronghold_construction_validate(&world));
}

static void test_no_builders_and_insufficient_resources(void)
{
    StrongholdConstructionWorld world = make_world();
    const StrongholdResourceAmount costs[] = {{ WOOD, 100u }};
    const StrongholdConstructionSpec unaffordable = {
        .order_id = 20u, .blueprint_id = 1u, .target_tile = 900u,
        .costs = costs, .cost_count = 1u, .required_work = 1u
    };
    StrongholdEconomyStatus economy;
    assert(stronghold_construction_enqueue(
        &world, &unaffordable, &economy) ==
        STRONGHOLD_CONSTRUCTION_ECONOMY_FAILURE);
    assert(economy == STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE);
    assert(world.inventory.reserved[WOOD] == 0u);

    assert(stronghold_construction_set_builder_count(&world, 0u) ==
           STRONGHOLD_CONSTRUCTION_OK);
    const StrongholdConstructionSpec valid = {
        .order_id = 21u, .blueprint_id = 1u, .target_tile = 901u,
        .required_work = 1u
    };
    assert(stronghold_construction_enqueue(&world, &valid, &economy) ==
           STRONGHOLD_CONSTRUCTION_OK);
    assert(stronghold_construction_tick(&world) ==
           STRONGHOLD_CONSTRUCTION_NO_BUILDERS);
    assert(world.active_order_id == 0u);
    assert(stronghold_construction_set_builder_count(&world, 1u) ==
           STRONGHOLD_CONSTRUCTION_OK);
    assert(stronghold_construction_tick(&world) == STRONGHOLD_CONSTRUCTION_OK);
    assert(stronghold_construction_tick(&world) == STRONGHOLD_CONSTRUCTION_OK);
    assert(world.building_count == 1u);
}

int main(void)
{
    test_reserve_build_progress_and_commit();
    test_queue_reservation_and_tile_exclusion();
    test_no_builders_and_insufficient_resources();
    puts("PASS: construction simulation, builder work, tile exclusion and atomic costs");
    return 0;
}
