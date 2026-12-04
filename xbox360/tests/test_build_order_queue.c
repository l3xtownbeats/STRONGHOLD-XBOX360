#include "build_order_queue.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static StrongholdInventory make_inventory(void)
{
    const uint32_t capacities[STRONGHOLD_ECONOMY_RESOURCE_SLOTS] = {
        [0] = 100u, [1] = 50u
    };
    StrongholdInventory inventory;
    assert(stronghold_inventory_init(&inventory, capacities,
        STRONGHOLD_ECONOMY_RESOURCE_SLOTS) == STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, 0u, 70u) == STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, 1u, 30u) == STRONGHOLD_ECONOMY_OK);
    return inventory;
}

static void test_fifo_reserve_complete_cancel(void)
{
    StrongholdInventory inventory = make_inventory();
    StrongholdBuildOrder slots[3];
    StrongholdBuildOrderQueue queue;
    assert(stronghold_build_queue_init(&queue, slots, 3u) == STRONGHOLD_BUILD_QUEUE_OK);

    const StrongholdResourceAmount first_cost[] = {{0u, 20u}, {1u, 5u}};
    const StrongholdResourceAmount second_cost[] = {{0u, 30u}, {1u, 10u}};
    const StrongholdBuildOrderSpec first = {
        .order_id = 101u, .blueprint_id = 7u, .target_tile = 0u,
        .rotation = 0u, .costs = first_cost, .cost_count = 2u
    };
    const StrongholdBuildOrderSpec second = {
        .order_id = 102u, .blueprint_id = 9u, .target_tile = 80399u,
        .rotation = 2u, .costs = second_cost, .cost_count = 2u
    };
    StrongholdEconomyStatus economy = STRONGHOLD_ECONOMY_INVALID_STATE;
    assert(stronghold_build_queue_enqueue(&queue, &inventory, &first, &economy) ==
           STRONGHOLD_BUILD_QUEUE_OK);
    assert(stronghold_build_queue_enqueue(&queue, &inventory, &second, &economy) ==
           STRONGHOLD_BUILD_QUEUE_OK);
    assert(inventory.reserved[0] == 50u && inventory.reserved[1] == 15u);

    const StrongholdBuildOrderSpec excessive = {
        .order_id = 103u, .blueprint_id = 10u, .target_tile = 1u,
        .costs = second_cost, .cost_count = 2u
    };
    assert(stronghold_build_queue_enqueue(&queue, &inventory, &excessive, &economy) ==
           STRONGHOLD_BUILD_QUEUE_ECONOMY_FAILURE);
    assert(economy == STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE);
    assert(inventory.reserved[0] == 50u && inventory.reserved[1] == 15u);
    assert(stronghold_build_queue_find(&queue, 103u) == NULL);

    uint32_t active_id = 0u;
    assert(stronghold_build_queue_start_next(&queue, &active_id) == STRONGHOLD_BUILD_QUEUE_OK);
    assert(active_id == 101u);
    assert(stronghold_build_queue_start_next(&queue, &active_id) ==
           STRONGHOLD_BUILD_QUEUE_ACTIVE_EXISTS);
    const StrongholdBuildOrder *active = stronghold_build_queue_find(&queue, 101u);
    assert(active != NULL && active->state == STRONGHOLD_BUILD_ORDER_ACTIVE);
    assert(active->blueprint_id == 7u && active->target_tile == 0u);

    assert(stronghold_build_queue_complete(&queue, &inventory, 101u, &economy) ==
           STRONGHOLD_BUILD_QUEUE_OK);
    assert(inventory.quantity[0] == 50u && inventory.quantity[1] == 25u);
    assert(inventory.reserved[0] == 30u && inventory.reserved[1] == 10u);
    assert(stronghold_build_queue_find(&queue, 101u) == NULL);

    assert(stronghold_build_queue_start_next(&queue, &active_id) == STRONGHOLD_BUILD_QUEUE_OK);
    assert(active_id == 102u);
    assert(stronghold_build_queue_cancel(&queue, &inventory, 102u, &economy) ==
           STRONGHOLD_BUILD_QUEUE_OK);
    assert(inventory.quantity[0] == 50u && inventory.quantity[1] == 25u);
    assert(inventory.reserved[0] == 0u && inventory.reserved[1] == 0u);
    assert(stronghold_build_queue_start_next(&queue, &active_id) == STRONGHOLD_BUILD_QUEUE_EMPTY);
    assert(stronghold_inventory_validate(&inventory));
}

static void test_invalid_and_atomic_specs(void)
{
    StrongholdInventory inventory = make_inventory();
    StrongholdBuildOrder slots[1];
    StrongholdBuildOrderQueue queue;
    assert(stronghold_build_queue_init(&queue, slots, 1u) == STRONGHOLD_BUILD_QUEUE_OK);
    const StrongholdResourceAmount duplicate_cost[] = {{0u, 1u}, {0u, 2u}};
    const StrongholdBuildOrderSpec duplicate = {
        .order_id = 201u, .blueprint_id = 1u, .target_tile = 42u,
        .costs = duplicate_cost, .cost_count = 2u
    };
    StrongholdEconomyStatus economy = STRONGHOLD_ECONOMY_OK;
    assert(stronghold_build_queue_enqueue(&queue, &inventory, &duplicate, &economy) ==
           STRONGHOLD_BUILD_QUEUE_ECONOMY_FAILURE);
    assert(economy == STRONGHOLD_ECONOMY_DUPLICATE_RESOURCE);
    assert(inventory.reserved[0] == 0u && slots[0].state == STRONGHOLD_BUILD_ORDER_FREE);

    const StrongholdResourceAmount simple_cost[] = {{0u, 2u}};
    const StrongholdBuildOrderSpec valid = {
        .order_id = 201u, .blueprint_id = 1u, .target_tile = 42u,
        .costs = simple_cost, .cost_count = 1u
    };
    assert(stronghold_build_queue_enqueue(&queue, &inventory, &valid, &economy) ==
           STRONGHOLD_BUILD_QUEUE_OK);
    assert(stronghold_build_queue_enqueue(&queue, &inventory, &valid, &economy) ==
           STRONGHOLD_BUILD_QUEUE_DUPLICATE_ID);
    const StrongholdBuildOrderSpec bad_tile = {
        .order_id = 202u, .blueprint_id = 1u, .target_tile = 80400u
    };
    assert(stronghold_build_queue_enqueue(&queue, &inventory, &bad_tile, &economy) ==
           STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT);
    const StrongholdBuildOrderSpec full = {
        .order_id = 203u, .blueprint_id = 1u, .target_tile = 43u
    };
    assert(stronghold_build_queue_enqueue(&queue, &inventory, &full, &economy) ==
           STRONGHOLD_BUILD_QUEUE_FULL);
    assert(stronghold_build_queue_cancel(&queue, &inventory, 201u, &economy) ==
           STRONGHOLD_BUILD_QUEUE_OK);
    assert(inventory.reserved[0] == 0u);
}

int main(void)
{
    test_fifo_reserve_complete_cancel();
    test_invalid_and_atomic_specs();
    puts("PASS: FIFO build orders reserve, commit and cancel resources atomically");
    return 0;
}
