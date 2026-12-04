#include "economy_inventory.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { WOOD = 0u, STONE = 1u, FOOD = 2u, GOLD = 3u };

static StrongholdInventory make_inventory(void)
{
    const uint32_t capacities[STRONGHOLD_ECONOMY_RESOURCE_SLOTS] = {
        100u, 50u, 80u, 1000u
    };
    StrongholdInventory inventory;
    assert(stronghold_inventory_init(
        &inventory, capacities, STRONGHOLD_ECONOMY_RESOURCE_SLOTS) ==
        STRONGHOLD_ECONOMY_OK);
    return inventory;
}

static void test_basic_stock_and_capacity(void)
{
    StrongholdInventory inventory = make_inventory();
    assert(stronghold_inventory_add(&inventory, WOOD, 80u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, WOOD, 21u) ==
           STRONGHOLD_ECONOMY_CAPACITY_EXCEEDED);
    assert(stronghold_inventory_set_capacity(&inventory, WOOD, 79u) ==
           STRONGHOLD_ECONOMY_CAPACITY_EXCEEDED);
    assert(stronghold_inventory_set_capacity(&inventory, WOOD, 120u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, WOOD, 20u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_consume(&inventory, WOOD, 25u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_consume(&inventory, WOOD, 100u) ==
           STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE);
    assert(stronghold_inventory_validate(&inventory));
}

static void test_reservation_commit_and_cancel(void)
{
    StrongholdInventory inventory = make_inventory();
    uint32_t quantity, reserved, available, capacity;
    assert(stronghold_inventory_add(&inventory, WOOD, 40u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_reserve(&inventory, WOOD, 30u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_consume(&inventory, WOOD, 11u) ==
           STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE);
    assert(stronghold_inventory_get(
        &inventory, WOOD, &quantity, &reserved, &available, &capacity));
    assert(quantity == 40u && reserved == 30u &&
           available == 10u && capacity == 100u);

    assert(stronghold_inventory_release_reservation(&inventory, WOOD, 10u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_commit_reservation(&inventory, WOOD, 20u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_get(
        &inventory, WOOD, &quantity, &reserved, &available, &capacity));
    assert(quantity == 20u && reserved == 0u && available == 20u);
}

static void test_atomic_build_cost_transaction(void)
{
    StrongholdInventory inventory = make_inventory();
    const StrongholdResourceDelta valid_cost[] = {
        { WOOD, 12u, 0u },
        { STONE, 6u, 0u },
        { GOLD, 0u, 4u }
    };
    const StrongholdResourceDelta invalid_cost[] = {
        { WOOD, 9u, 0u },
        { STONE, 51u, 0u },
        { GOLD, 0u, 4u }
    };
    assert(stronghold_inventory_add(&inventory, WOOD, 30u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, STONE, 20u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, GOLD, 100u) ==
           STRONGHOLD_ECONOMY_OK);

    assert(stronghold_inventory_apply(
        &inventory, invalid_cost,
        sizeof(invalid_cost) / sizeof(invalid_cost[0])) ==
        STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE);
    assert(inventory.quantity[WOOD] == 30u);
    assert(inventory.quantity[STONE] == 20u);
    assert(inventory.quantity[GOLD] == 100u);

    assert(stronghold_inventory_apply(
        &inventory, valid_cost,
        sizeof(valid_cost) / sizeof(valid_cost[0])) ==
        STRONGHOLD_ECONOMY_OK);
    assert(inventory.quantity[WOOD] == 18u);
    assert(inventory.quantity[STONE] == 14u);
    assert(inventory.quantity[GOLD] == 104u);
}

static void test_production_capacity_and_overflow(void)
{
    StrongholdInventory inventory = make_inventory();
    const StrongholdResourceDelta full_store[] = { { FOOD, 0u, 81u } };
    const StrongholdResourceDelta overflow[] = { { GOLD, 0u, UINT32_MAX } };
    assert(stronghold_inventory_add(&inventory, FOOD, 80u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_apply(
        &inventory, full_store, 1u) ==
        STRONGHOLD_ECONOMY_CAPACITY_EXCEEDED);
    assert(inventory.quantity[FOOD] == 80u);
    assert(stronghold_inventory_add(&inventory, GOLD, 1u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_apply(
        &inventory, overflow, 1u) ==
        STRONGHOLD_ECONOMY_ARITHMETIC_OVERFLOW);
    assert(inventory.quantity[GOLD] == 1u);
}

static void test_duplicate_and_invalid_ids(void)
{
    StrongholdInventory inventory = make_inventory();
    const StrongholdResourceDelta duplicate[] = {
        { WOOD, 1u, 0u }, { WOOD, 0u, 1u }
    };
    const StrongholdResourceDelta invalid[] = {
        { STRONGHOLD_ECONOMY_RESOURCE_SLOTS, 0u, 1u }
    };
    assert(stronghold_inventory_apply(&inventory, duplicate, 2u) ==
           STRONGHOLD_ECONOMY_DUPLICATE_RESOURCE);
    assert(stronghold_inventory_apply(&inventory, invalid, 1u) ==
           STRONGHOLD_ECONOMY_INVALID_RESOURCE);
    assert(stronghold_inventory_apply(&inventory, NULL, 0u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_apply(&inventory, NULL, 1u) ==
           STRONGHOLD_ECONOMY_INVALID_ARGUMENT);
}

static void test_invalid_state_and_arguments(void)
{
    StrongholdInventory inventory = make_inventory();
    assert(stronghold_inventory_add(&inventory, WOOD, 2u) ==
           STRONGHOLD_ECONOMY_OK);
    inventory.reserved[WOOD] = 3u;
    assert(!stronghold_inventory_validate(&inventory));
    assert(stronghold_inventory_add(&inventory, WOOD, 1u) ==
           STRONGHOLD_ECONOMY_INVALID_STATE);
    assert(stronghold_inventory_init(NULL, inventory.capacity,
        STRONGHOLD_ECONOMY_RESOURCE_SLOTS) ==
        STRONGHOLD_ECONOMY_INVALID_ARGUMENT);
}


static void test_atomic_batch_reservations(void)
{
    StrongholdInventory inventory = make_inventory();
    uint32_t quantity, reserved, available, capacity;
    const StrongholdResourceAmount build_cost[] = {
        { WOOD, 25u }, { STONE, 12u }, { GOLD, 7u }
    };
    const StrongholdResourceAmount excessive[] = {
        { WOOD, 10u }, { STONE, 51u }
    };
    const StrongholdResourceAmount duplicate[] = {
        { WOOD, 1u }, { WOOD, 2u }
    };

    assert(stronghold_inventory_add(&inventory, WOOD, 40u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, STONE, 20u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, GOLD, 50u) ==
           STRONGHOLD_ECONOMY_OK);

    assert(stronghold_inventory_reserve_many(
        &inventory, excessive, 2u) ==
        STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE);
    assert(inventory.reserved[WOOD] == 0u);
    assert(inventory.reserved[STONE] == 0u);

    assert(stronghold_inventory_reserve_many(
        &inventory, duplicate, 2u) ==
        STRONGHOLD_ECONOMY_DUPLICATE_RESOURCE);
    assert(inventory.reserved[WOOD] == 0u);

    assert(stronghold_inventory_reserve_many(
        &inventory, build_cost, 3u) == STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_get(
        &inventory, WOOD, &quantity, &reserved, &available, &capacity));
    assert(quantity == 40u && reserved == 25u && available == 15u);

    const StrongholdResourceAmount too_much_to_commit[] = {
        { WOOD, 25u }, { STONE, 13u }
    };
    assert(stronghold_inventory_commit_many(
        &inventory, too_much_to_commit, 2u) ==
        STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE);
    assert(inventory.quantity[WOOD] == 40u);
    assert(inventory.quantity[STONE] == 20u);
    assert(inventory.reserved[WOOD] == 25u);
    assert(inventory.reserved[STONE] == 12u);

    const StrongholdResourceAmount partial_release[] = {
        { WOOD, 5u }, { STONE, 2u }, { GOLD, 1u }
    };
    assert(stronghold_inventory_release_many(
        &inventory, partial_release, 3u) == STRONGHOLD_ECONOMY_OK);
    assert(inventory.reserved[WOOD] == 20u);
    assert(inventory.reserved[STONE] == 10u);
    assert(inventory.reserved[GOLD] == 6u);

    const StrongholdResourceAmount final_commit[] = {
        { WOOD, 20u }, { STONE, 10u }, { GOLD, 6u }
    };
    assert(stronghold_inventory_commit_many(
        &inventory, final_commit, 3u) == STRONGHOLD_ECONOMY_OK);
    assert(inventory.quantity[WOOD] == 20u);
    assert(inventory.quantity[STONE] == 10u);
    assert(inventory.quantity[GOLD] == 44u);
    assert(stronghold_inventory_validate(&inventory));
}

static void test_empty_and_invalid_batches(void)
{
    StrongholdInventory inventory = make_inventory();
    assert(stronghold_inventory_reserve_many(&inventory, NULL, 0u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_release_many(&inventory, NULL, 0u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_commit_many(&inventory, NULL, 0u) ==
           STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_reserve_many(&inventory, NULL, 1u) ==
           STRONGHOLD_ECONOMY_INVALID_ARGUMENT);
    const StrongholdResourceAmount invalid[] = {
        { STRONGHOLD_ECONOMY_RESOURCE_SLOTS, 1u }
    };
    assert(stronghold_inventory_reserve_many(&inventory, invalid, 1u) ==
           STRONGHOLD_ECONOMY_INVALID_RESOURCE);
}

int main(void)
{
    test_basic_stock_and_capacity();
    test_reservation_commit_and_cancel();
    test_atomic_build_cost_transaction();
    test_production_capacity_and_overflow();
    test_duplicate_and_invalid_ids();
    test_invalid_state_and_arguments();
    test_atomic_batch_reservations();
    test_empty_and_invalid_batches();
    puts("PASS: deterministic transactional resource inventory");
    return 0;
}
