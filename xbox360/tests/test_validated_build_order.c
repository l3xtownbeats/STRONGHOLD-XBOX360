#include "validated_build_order.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    StrongholdPlacementResult result;
    bool available;
    unsigned calls;
} FakeValidator;

static bool validate(void *context, const StrongholdPlacementQuery *query,
                     StrongholdPlacementResult *result)
{
    FakeValidator *fake = (FakeValidator *)context;
    (void)query;
    ++fake->calls;
    if (!fake->available)
        return false;
    *result = fake->result;
    return true;
}

typedef struct {
    StrongholdResourceAmount amounts[2];
    bool available;
    unsigned calls;
} FakeCosts;

static bool costs(void *context, uint16_t blueprint,
                  const StrongholdResourceAmount **amounts, size_t *count)
{
    FakeCosts *fake = (FakeCosts *)context;
    ++fake->calls;
    if (!fake->available || blueprint != 7u)
        return false;
    *amounts = fake->amounts;
    *count = 2u;
    return true;
}

int main(void)
{
    uint32_t capacities[STRONGHOLD_ECONOMY_RESOURCE_SLOTS];
    for (size_t i = 0u; i < STRONGHOLD_ECONOMY_RESOURCE_SLOTS; ++i)
        capacities[i] = 100u;
    StrongholdInventory inventory;
    assert(stronghold_inventory_init(&inventory, capacities,
        STRONGHOLD_ECONOMY_RESOURCE_SLOTS) == STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, 0u, 50u) == STRONGHOLD_ECONOMY_OK);
    assert(stronghold_inventory_add(&inventory, 1u, 30u) == STRONGHOLD_ECONOMY_OK);

    StrongholdBuildOrder slots[4];
    StrongholdBuildOrderQueue queue;
    assert(stronghold_build_queue_init(&queue, slots, 4u) == STRONGHOLD_BUILD_QUEUE_OK);

    FakeValidator validator = {
        { STRONGHOLD_PLACEMENT_VALID, STRONGHOLD_PLACEMENT_REASON_NONE },
        true, 0u
    };
    FakeCosts cost_table = {
        { { 0u, 10u }, { 1u, 5u } }, true, 0u
    };
    const StrongholdPlacementQuery query = { 7u, 0u, 199u, 1u };
    const uint32_t tile = 0u;
    StrongholdValidatedBuildResult result;

    result = stronghold_validated_build_enqueue(validate, &validator,
        costs, &cost_table, &queue, &inventory, 1u, &query, tile, 17u);
    assert(result.status == STRONGHOLD_VALIDATED_BUILD_NOT_STABLE);
    assert(inventory.reserved[0] == 0u && queue.slots[0].state == STRONGHOLD_BUILD_ORDER_FREE);

    result = stronghold_validated_build_enqueue(validate, &validator,
        costs, &cost_table, &queue, &inventory, 1u, &query, tile, 18u);
    assert(result.status == STRONGHOLD_VALIDATED_BUILD_OK);
    assert(inventory.reserved[0] == 10u && inventory.reserved[1] == 5u);
    assert(queue.slots[0].target_tile == tile);
    assert(queue.slots[0].rotation == 1u);

    result = stronghold_validated_build_enqueue(validate, &validator,
        costs, &cost_table, &queue, &inventory, 1u, &query, tile, 18u);
    assert(result.status == STRONGHOLD_VALIDATED_BUILD_QUEUE_REJECTED);
    assert(inventory.reserved[0] == 10u && inventory.reserved[1] == 5u);

    validator.result.status = STRONGHOLD_PLACEMENT_INVALID;
    validator.result.reason = STRONGHOLD_PLACEMENT_REASON_WATER;
    result = stronghold_validated_build_enqueue(validate, &validator,
        costs, &cost_table, &queue, &inventory, 2u, &query, tile, 99u);
    assert(result.status == STRONGHOLD_VALIDATED_BUILD_PLACEMENT_REJECTED);
    assert(inventory.reserved[0] == 10u);

    validator.result.status = STRONGHOLD_PLACEMENT_VALID;
    result = stronghold_validated_build_enqueue(validate, &validator,
        NULL, &cost_table, &queue, &inventory, 3u, &query, tile, 18u);
    assert(result.status == STRONGHOLD_VALIDATED_BUILD_INVALID_ARGUMENT);

    result = stronghold_validated_build_enqueue(validate, &validator,
        costs, &cost_table, &queue, &inventory, 4u, &query, 123456u, 18u);
    assert(result.status == STRONGHOLD_VALIDATED_BUILD_INVALID_ARGUMENT);

    cost_table.available = false;
    result = stronghold_validated_build_enqueue(validate, &validator,
        costs, &cost_table, &queue, &inventory, 5u, &query, tile, 18u);
    assert(result.status == STRONGHOLD_VALIDATED_BUILD_COSTS_UNAVAILABLE);
    assert(inventory.reserved[0] == 10u);

    puts("validated build enqueue: PASS (validator, tile identity, 18-frame gate, cost lookup, atomic reserve, fail-closed)");
    return 0;
}
