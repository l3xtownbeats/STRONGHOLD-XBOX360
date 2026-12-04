#include "build_order_queue.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "map_tiles.h"

static bool valid_tile(uint32_t tile)
{
    StrongholdMapTilePosition position;
    return stronghold_map_tile_position(tile, &position);
}

static bool queue_is_valid(const StrongholdBuildOrderQueue *queue)
{
    if (queue == NULL || queue->slots == NULL || queue->capacity == 0u ||
        queue->capacity > STRONGHOLD_BUILD_QUEUE_MAX_ORDERS ||
        queue->next_sequence == 0u)
        return false;

    uint32_t active_count = 0u;
    for (uint32_t i = 0u; i < queue->capacity; ++i) {
        const StrongholdBuildOrder *order = &queue->slots[i];
        if (order->state == STRONGHOLD_BUILD_ORDER_FREE)
            continue;
        if (order->state != STRONGHOLD_BUILD_ORDER_QUEUED &&
            order->state != STRONGHOLD_BUILD_ORDER_ACTIVE)
            return false;
        if (order->order_id == 0u || order->sequence == 0u ||
            order->sequence >= queue->next_sequence ||
            order->cost_count > STRONGHOLD_ECONOMY_RESOURCE_SLOTS ||
            !valid_tile(order->target_tile))
            return false;
        if (order->state == STRONGHOLD_BUILD_ORDER_ACTIVE && ++active_count > 1u)
            return false;

        bool seen[STRONGHOLD_ECONOMY_RESOURCE_SLOTS] = { false };
        for (uint32_t c = 0u; c < order->cost_count; ++c) {
            const uint8_t id = order->costs[c].resource_id;
            if (id >= STRONGHOLD_ECONOMY_RESOURCE_SLOTS || seen[id])
                return false;
            seen[id] = true;
        }
        for (uint32_t j = i + 1u; j < queue->capacity; ++j) {
            const StrongholdBuildOrder *other = &queue->slots[j];
            if (other->state != STRONGHOLD_BUILD_ORDER_FREE &&
                (other->order_id == order->order_id ||
                 other->sequence == order->sequence))
                return false;
        }
    }
    return true;
}

static void economy_result(StrongholdEconomyStatus *out,
                           StrongholdEconomyStatus value)
{
    if (out != NULL)
        *out = value;
}

const StrongholdBuildOrder *stronghold_build_queue_find(
    const StrongholdBuildOrderQueue *queue, uint32_t order_id)
{
    if (!queue_is_valid(queue) || order_id == 0u)
        return NULL;
    for (uint32_t i = 0u; i < queue->capacity; ++i) {
        const StrongholdBuildOrder *order = &queue->slots[i];
        if (order->state != STRONGHOLD_BUILD_ORDER_FREE &&
            order->order_id == order_id)
            return order;
    }
    return NULL;
}


const StrongholdBuildOrder *stronghold_build_queue_active(
    const StrongholdBuildOrderQueue *queue)
{
    if (!queue_is_valid(queue))
        return NULL;
    for (uint32_t i = 0u; i < queue->capacity; ++i) {
        if (queue->slots[i].state == STRONGHOLD_BUILD_ORDER_ACTIVE)
            return &queue->slots[i];
    }
    return NULL;
}

bool stronghold_build_queue_validate(
    const StrongholdBuildOrderQueue *queue)
{
    return queue_is_valid(queue);
}

StrongholdBuildQueueStatus stronghold_build_queue_init(
    StrongholdBuildOrderQueue *queue, StrongholdBuildOrder *storage,
    uint32_t capacity)
{
    if (queue == NULL || storage == NULL || capacity == 0u ||
        capacity > STRONGHOLD_BUILD_QUEUE_MAX_ORDERS)
        return STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT;
    memset(storage, 0, (size_t)capacity * sizeof(*storage));
    *queue = (StrongholdBuildOrderQueue){ storage, capacity, 1u };
    return STRONGHOLD_BUILD_QUEUE_OK;
}

StrongholdBuildQueueStatus stronghold_build_queue_enqueue(
    StrongholdBuildOrderQueue *queue, StrongholdInventory *inventory,
    const StrongholdBuildOrderSpec *spec,
    StrongholdEconomyStatus *economy_status)
{
    economy_result(economy_status, STRONGHOLD_ECONOMY_OK);
    if (!queue_is_valid(queue) || inventory == NULL || spec == NULL ||
        spec->order_id == 0u || !valid_tile(spec->target_tile) ||
        (spec->costs == NULL && spec->cost_count != 0u) ||
        spec->cost_count > STRONGHOLD_ECONOMY_RESOURCE_SLOTS)
        return STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT;
    if (queue->next_sequence == UINT64_MAX)
        return STRONGHOLD_BUILD_QUEUE_SEQUENCE_EXHAUSTED;

    uint32_t free_index = UINT32_MAX;
    for (uint32_t i = 0u; i < queue->capacity; ++i) {
        const StrongholdBuildOrder *order = &queue->slots[i];
        if (order->state == STRONGHOLD_BUILD_ORDER_FREE) {
            if (free_index == UINT32_MAX)
                free_index = i;
        } else if (order->order_id == spec->order_id) {
            return STRONGHOLD_BUILD_QUEUE_DUPLICATE_ID;
        }
    }
    if (free_index == UINT32_MAX)
        return STRONGHOLD_BUILD_QUEUE_FULL;

    StrongholdBuildOrder candidate = {
        .order_id = spec->order_id,
        .sequence = queue->next_sequence,
        .blueprint_id = spec->blueprint_id,
        .target_tile = spec->target_tile,
        .rotation = spec->rotation,
        .cost_count = (uint8_t)spec->cost_count,
        .state = STRONGHOLD_BUILD_ORDER_QUEUED
    };
    if (spec->cost_count != 0u)
        memcpy(candidate.costs, spec->costs,
               spec->cost_count * sizeof(candidate.costs[0]));

    const StrongholdEconomyStatus reserved = stronghold_inventory_reserve_many(
        inventory, candidate.costs, candidate.cost_count);
    if (reserved != STRONGHOLD_ECONOMY_OK) {
        economy_result(economy_status, reserved);
        return STRONGHOLD_BUILD_QUEUE_ECONOMY_FAILURE;
    }

    queue->slots[free_index] = candidate;
    ++queue->next_sequence;
    return STRONGHOLD_BUILD_QUEUE_OK;
}

StrongholdBuildQueueStatus stronghold_build_queue_start_next(
    StrongholdBuildOrderQueue *queue, uint32_t *order_id)
{
    if (!queue_is_valid(queue) || order_id == NULL)
        return STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT;

    uint32_t selected = UINT32_MAX;
    uint64_t oldest = UINT64_MAX;
    for (uint32_t i = 0u; i < queue->capacity; ++i) {
        const StrongholdBuildOrder *order = &queue->slots[i];
        if (order->state == STRONGHOLD_BUILD_ORDER_ACTIVE)
            return STRONGHOLD_BUILD_QUEUE_ACTIVE_EXISTS;
        if (order->state == STRONGHOLD_BUILD_ORDER_QUEUED &&
            order->sequence < oldest) {
            oldest = order->sequence;
            selected = i;
        }
    }
    if (selected == UINT32_MAX)
        return STRONGHOLD_BUILD_QUEUE_EMPTY;

    queue->slots[selected].state = STRONGHOLD_BUILD_ORDER_ACTIVE;
    *order_id = queue->slots[selected].order_id;
    return STRONGHOLD_BUILD_QUEUE_OK;
}

StrongholdBuildQueueStatus stronghold_build_queue_complete(
    StrongholdBuildOrderQueue *queue, StrongholdInventory *inventory,
    uint32_t order_id, StrongholdEconomyStatus *economy_status)
{
    economy_result(economy_status, STRONGHOLD_ECONOMY_OK);
    if (!queue_is_valid(queue) || inventory == NULL || order_id == 0u)
        return STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT;

    for (uint32_t i = 0u; i < queue->capacity; ++i) {
        StrongholdBuildOrder *order = &queue->slots[i];
        if (order->state == STRONGHOLD_BUILD_ORDER_FREE ||
            order->order_id != order_id)
            continue;
        if (order->state != STRONGHOLD_BUILD_ORDER_ACTIVE)
            return STRONGHOLD_BUILD_QUEUE_NOT_ACTIVE;
        const StrongholdEconomyStatus committed = stronghold_inventory_commit_many(
            inventory, order->costs, order->cost_count);
        if (committed != STRONGHOLD_ECONOMY_OK) {
            economy_result(economy_status, committed);
            return STRONGHOLD_BUILD_QUEUE_ECONOMY_FAILURE;
        }
        memset(order, 0, sizeof(*order));
        return STRONGHOLD_BUILD_QUEUE_OK;
    }
    return STRONGHOLD_BUILD_QUEUE_NOT_FOUND;
}

StrongholdBuildQueueStatus stronghold_build_queue_cancel(
    StrongholdBuildOrderQueue *queue, StrongholdInventory *inventory,
    uint32_t order_id, StrongholdEconomyStatus *economy_status)
{
    economy_result(economy_status, STRONGHOLD_ECONOMY_OK);
    if (!queue_is_valid(queue) || inventory == NULL || order_id == 0u)
        return STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT;

    for (uint32_t i = 0u; i < queue->capacity; ++i) {
        StrongholdBuildOrder *order = &queue->slots[i];
        if (order->state == STRONGHOLD_BUILD_ORDER_FREE ||
            order->order_id != order_id)
            continue;
        const StrongholdEconomyStatus released = stronghold_inventory_release_many(
            inventory, order->costs, order->cost_count);
        if (released != STRONGHOLD_ECONOMY_OK) {
            economy_result(economy_status, released);
            return STRONGHOLD_BUILD_QUEUE_ECONOMY_FAILURE;
        }
        memset(order, 0, sizeof(*order));
        return STRONGHOLD_BUILD_QUEUE_OK;
    }
    return STRONGHOLD_BUILD_QUEUE_NOT_FOUND;
}
