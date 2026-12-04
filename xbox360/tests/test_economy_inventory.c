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

int main(void)
{
    test_basic_stock_and_capacity();
    test_reservation_commit_and_cancel();
    test_atomic_build_cost_transaction();
    test_production_capacity_and_overflow();
    test_duplicate_and_invalid_ids();
    test_invalid_state_and_arguments();
    puts("PASS: deterministic transactional resource inventory");
    return 0;
}
