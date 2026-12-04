#include "economy_inventory.h"

#include <string.h>

static bool valid_resource_id(uint8_t resource_id)
{
    return resource_id < STRONGHOLD_ECONOMY_RESOURCE_SLOTS;
}

bool stronghold_inventory_validate(const StrongholdInventory *inventory)
{
    if (inventory == NULL)
        return false;
    for (uint32_t resource = 0u;
         resource < STRONGHOLD_ECONOMY_RESOURCE_SLOTS;
         ++resource) {
        if (inventory->reserved[resource] > inventory->quantity[resource] ||
            inventory->quantity[resource] > inventory->capacity[resource])
            return false;
    }
    return true;
}

static StrongholdEconomyStatus validate_slot(
    const StrongholdInventory *inventory,
    uint8_t resource_id)
{
    if (inventory == NULL)
        return STRONGHOLD_ECONOMY_INVALID_ARGUMENT;
    if (!valid_resource_id(resource_id))
        return STRONGHOLD_ECONOMY_INVALID_RESOURCE;
    if (inventory->reserved[resource_id] > inventory->quantity[resource_id] ||
        inventory->quantity[resource_id] > inventory->capacity[resource_id])
        return STRONGHOLD_ECONOMY_INVALID_STATE;
    return STRONGHOLD_ECONOMY_OK;
}

StrongholdEconomyStatus stronghold_inventory_init(
    StrongholdInventory *inventory,
    const uint32_t *capacities,
    size_t capacity_count)
{
    if (inventory == NULL || capacities == NULL ||
        capacity_count != STRONGHOLD_ECONOMY_RESOURCE_SLOTS)
        return STRONGHOLD_ECONOMY_INVALID_ARGUMENT;

    memset(inventory, 0, sizeof(*inventory));
    memcpy(inventory->capacity, capacities, sizeof(inventory->capacity));
    return STRONGHOLD_ECONOMY_OK;
}

StrongholdEconomyStatus stronghold_inventory_set_capacity(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t capacity)
{
    const StrongholdEconomyStatus status = validate_slot(inventory, resource_id);
    if (status != STRONGHOLD_ECONOMY_OK)
        return status;
    if (capacity < inventory->quantity[resource_id])
        return STRONGHOLD_ECONOMY_CAPACITY_EXCEEDED;
    inventory->capacity[resource_id] = capacity;
    return STRONGHOLD_ECONOMY_OK;
}

StrongholdEconomyStatus stronghold_inventory_add(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount)
{
    const StrongholdEconomyStatus status = validate_slot(inventory, resource_id);
    if (status != STRONGHOLD_ECONOMY_OK)
        return status;

    const uint32_t current = inventory->quantity[resource_id];
    if (amount > UINT32_MAX - current)
        return STRONGHOLD_ECONOMY_ARITHMETIC_OVERFLOW;
    const uint32_t updated = current + amount;
    if (updated > inventory->capacity[resource_id])
        return STRONGHOLD_ECONOMY_CAPACITY_EXCEEDED;
    inventory->quantity[resource_id] = updated;
    return STRONGHOLD_ECONOMY_OK;
}

StrongholdEconomyStatus stronghold_inventory_consume(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount)
{
    const StrongholdEconomyStatus status = validate_slot(inventory, resource_id);
    if (status != STRONGHOLD_ECONOMY_OK)
        return status;

    const uint32_t available =
        inventory->quantity[resource_id] - inventory->reserved[resource_id];
    if (amount > available)
        return STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE;
    inventory->quantity[resource_id] -= amount;
    return STRONGHOLD_ECONOMY_OK;
}

StrongholdEconomyStatus stronghold_inventory_reserve(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount)
{
    const StrongholdEconomyStatus status = validate_slot(inventory, resource_id);
    if (status != STRONGHOLD_ECONOMY_OK)
        return status;

    const uint32_t available =
        inventory->quantity[resource_id] - inventory->reserved[resource_id];
    if (amount > available)
        return STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE;
    inventory->reserved[resource_id] += amount;
    return STRONGHOLD_ECONOMY_OK;
}

StrongholdEconomyStatus stronghold_inventory_release_reservation(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount)
{
    const StrongholdEconomyStatus status = validate_slot(inventory, resource_id);
    if (status != STRONGHOLD_ECONOMY_OK)
        return status;
    if (amount > inventory->reserved[resource_id])
        return STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE;

    inventory->reserved[resource_id] -= amount;
    return STRONGHOLD_ECONOMY_OK;
}

StrongholdEconomyStatus stronghold_inventory_commit_reservation(
    StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t amount)
{
    const StrongholdEconomyStatus status = validate_slot(inventory, resource_id);
    if (status != STRONGHOLD_ECONOMY_OK)
        return status;
    if (amount > inventory->reserved[resource_id])
        return STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE;

    inventory->reserved[resource_id] -= amount;
    inventory->quantity[resource_id] -= amount;
    return STRONGHOLD_ECONOMY_OK;
}


typedef enum {
    INVENTORY_BATCH_RESERVE = 0,
    INVENTORY_BATCH_RELEASE,
    INVENTORY_BATCH_COMMIT
} InventoryBatchOperation;

static StrongholdEconomyStatus inventory_apply_reservation_batch(
    StrongholdInventory *inventory,
    const StrongholdResourceAmount *amounts,
    size_t amount_count,
    InventoryBatchOperation operation)
{
    if (inventory == NULL || (amounts == NULL && amount_count != 0u))
        return STRONGHOLD_ECONOMY_INVALID_ARGUMENT;
    if (!stronghold_inventory_validate(inventory))
        return STRONGHOLD_ECONOMY_INVALID_STATE;
    if (amount_count > STRONGHOLD_ECONOMY_RESOURCE_SLOTS)
        return STRONGHOLD_ECONOMY_INVALID_ARGUMENT;

    bool seen[STRONGHOLD_ECONOMY_RESOURCE_SLOTS] = { false };
    for (size_t index = 0u; index < amount_count; ++index) {
        const uint8_t resource_id = amounts[index].resource_id;
        if (!valid_resource_id(resource_id))
            return STRONGHOLD_ECONOMY_INVALID_RESOURCE;
        if (seen[resource_id])
            return STRONGHOLD_ECONOMY_DUPLICATE_RESOURCE;
        seen[resource_id] = true;
    }

    for (size_t index = 0u; index < amount_count; ++index) {
        const uint8_t resource_id = amounts[index].resource_id;
        const uint32_t amount = amounts[index].amount;
        if (operation == INVENTORY_BATCH_RESERVE) {
            const uint32_t available =
                inventory->quantity[resource_id] -
                inventory->reserved[resource_id];
            if (amount > available)
                return STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE;
        } else if (amount > inventory->reserved[resource_id]) {
            return STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE;
        }
    }

    for (size_t index = 0u; index < amount_count; ++index) {
        const uint8_t resource_id = amounts[index].resource_id;
        const uint32_t amount = amounts[index].amount;
        if (operation == INVENTORY_BATCH_RESERVE) {
            inventory->reserved[resource_id] += amount;
        } else if (operation == INVENTORY_BATCH_RELEASE) {
            inventory->reserved[resource_id] -= amount;
        } else {
            inventory->reserved[resource_id] -= amount;
            inventory->quantity[resource_id] -= amount;
        }
    }
    return STRONGHOLD_ECONOMY_OK;
}

StrongholdEconomyStatus stronghold_inventory_reserve_many(
    StrongholdInventory *inventory,
    const StrongholdResourceAmount *amounts,
    size_t amount_count)
{
    return inventory_apply_reservation_batch(
        inventory, amounts, amount_count, INVENTORY_BATCH_RESERVE);
}

StrongholdEconomyStatus stronghold_inventory_release_many(
    StrongholdInventory *inventory,
    const StrongholdResourceAmount *amounts,
    size_t amount_count)
{
    return inventory_apply_reservation_batch(
        inventory, amounts, amount_count, INVENTORY_BATCH_RELEASE);
}

StrongholdEconomyStatus stronghold_inventory_commit_many(
    StrongholdInventory *inventory,
    const StrongholdResourceAmount *amounts,
    size_t amount_count)
{
    return inventory_apply_reservation_batch(
        inventory, amounts, amount_count, INVENTORY_BATCH_COMMIT);
}

StrongholdEconomyStatus stronghold_inventory_apply(
    StrongholdInventory *inventory,
    const StrongholdResourceDelta *deltas,
    size_t delta_count)
{
    if (inventory == NULL || (deltas == NULL && delta_count != 0u))
        return STRONGHOLD_ECONOMY_INVALID_ARGUMENT;
    if (!stronghold_inventory_validate(inventory))
        return STRONGHOLD_ECONOMY_INVALID_STATE;
    if (delta_count > STRONGHOLD_ECONOMY_RESOURCE_SLOTS)
        return STRONGHOLD_ECONOMY_INVALID_ARGUMENT;

    bool seen[STRONGHOLD_ECONOMY_RESOURCE_SLOTS] = { false };

    /*
     * Resolve transaction structure before evaluating resource sufficiency.
     * This makes duplicate-ID rejection deterministic and independent of
     * the current stock level or ordering of otherwise-invalid deltas.
     */
    for (size_t index = 0u; index < delta_count; ++index) {
        const uint8_t resource_id = deltas[index].resource_id;
        if (!valid_resource_id(resource_id))
            return STRONGHOLD_ECONOMY_INVALID_RESOURCE;
        if (seen[resource_id])
            return STRONGHOLD_ECONOMY_DUPLICATE_RESOURCE;
        seen[resource_id] = true;
    }

    /* Validate every arithmetic and capacity result before committing any. */
    for (size_t index = 0u; index < delta_count; ++index) {
        const uint8_t resource_id = deltas[index].resource_id;
        const uint32_t quantity = inventory->quantity[resource_id];
        const uint32_t reserved = inventory->reserved[resource_id];
        const uint32_t available = quantity - reserved;
        if (deltas[index].consume > available)
            return STRONGHOLD_ECONOMY_INSUFFICIENT_AVAILABLE;

        const uint32_t after_consume = quantity - deltas[index].consume;
        if (deltas[index].produce > UINT32_MAX - after_consume)
            return STRONGHOLD_ECONOMY_ARITHMETIC_OVERFLOW;
        if (after_consume + deltas[index].produce >
            inventory->capacity[resource_id])
            return STRONGHOLD_ECONOMY_CAPACITY_EXCEEDED;
    }

    for (size_t index = 0u; index < delta_count; ++index) {
        const uint8_t resource_id = deltas[index].resource_id;
        inventory->quantity[resource_id] =
            inventory->quantity[resource_id] -
            deltas[index].consume +
            deltas[index].produce;
    }
    return STRONGHOLD_ECONOMY_OK;
}

bool stronghold_inventory_get(
    const StrongholdInventory *inventory,
    uint8_t resource_id,
    uint32_t *quantity,
    uint32_t *reserved,
    uint32_t *available,
    uint32_t *capacity)
{
    if (inventory == NULL || !valid_resource_id(resource_id) ||
        !stronghold_inventory_validate(inventory))
        return false;
    if (quantity != NULL)
        *quantity = inventory->quantity[resource_id];
    if (reserved != NULL)
        *reserved = inventory->reserved[resource_id];
    if (available != NULL)
        *available = inventory->quantity[resource_id] -
                     inventory->reserved[resource_id];
    if (capacity != NULL)
        *capacity = inventory->capacity[resource_id];
    return true;
}
