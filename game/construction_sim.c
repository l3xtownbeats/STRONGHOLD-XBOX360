#include "construction_sim.h"

#include <string.h>

#include "../xbox360/map_tiles.h"

static bool tile_is_valid(uint32_t tile)
{
    StrongholdMapTilePosition position;
    return stronghold_map_tile_position(tile, &position);
}

static uint32_t pending_order_count(
    const StrongholdConstructionWorld *world)
{
    uint32_t count = 0u;
    for (uint32_t i = 0u; i < world->queue.capacity; ++i) {
        if (world->orders[i].state != STRONGHOLD_BUILD_ORDER_FREE)
            ++count;
    }
    return count;
}

static bool tile_is_reserved_or_built(
    const StrongholdConstructionWorld *world, uint32_t tile)
{
    for (uint32_t i = 0u; i < world->queue.capacity; ++i) {
        if (world->orders[i].state != STRONGHOLD_BUILD_ORDER_FREE &&
            world->orders[i].target_tile == tile)
            return true;
    }
    for (uint32_t i = 0u; i < world->building_count; ++i) {
        if (world->buildings[i].target_tile == tile)
            return true;
    }
    return false;
}

const StrongholdCompletedBuilding *stronghold_construction_find_building(
    const StrongholdConstructionWorld *world, uint32_t order_id)
{
    if (world == NULL || order_id == 0u)
        return NULL;
    for (uint32_t i = 0u; i < world->building_count; ++i) {
        if (world->buildings[i].order_id == order_id)
            return &world->buildings[i];
    }
    return NULL;
}

bool stronghold_construction_validate(
    const StrongholdConstructionWorld *world)
{
    if (world == NULL || world->queue.slots != world->orders ||
        world->queue.capacity != STRONGHOLD_BUILD_QUEUE_MAX_ORDERS ||
        world->building_count > STRONGHOLD_CONSTRUCTION_MAX_BUILDINGS ||
        world->builder_count > STRONGHOLD_CONSTRUCTION_MAX_BUILDERS ||
        world->work_per_builder_tick == 0u ||
        !stronghold_inventory_validate(&world->inventory))
        return false;

    uint32_t active_count = 0u;
    for (uint32_t i = 0u; i < world->queue.capacity; ++i) {
        const StrongholdBuildOrder *order = &world->orders[i];
        if (order->state == STRONGHOLD_BUILD_ORDER_FREE) {
            if (world->queued_work_required[i] != 0u)
                return false;
            continue;
        }
        if (world->queued_work_required[i] == 0u ||
            !tile_is_valid(order->target_tile))
            return false;
        if (order->state == STRONGHOLD_BUILD_ORDER_ACTIVE) {
            ++active_count;
            if (order->order_id != world->active_order_id ||
                world->queued_work_required[i] != world->active_work_required)
                return false;
        }
        for (uint32_t j = i + 1u; j < world->queue.capacity; ++j) {
            if (world->orders[j].state != STRONGHOLD_BUILD_ORDER_FREE &&
                (world->orders[j].target_tile == order->target_tile ||
                 world->orders[j].order_id == order->order_id))
                return false;
        }
        for (uint32_t j = 0u; j < world->building_count; ++j) {
            if (world->buildings[j].target_tile == order->target_tile ||
                world->buildings[j].order_id == order->order_id)
                return false;
        }
    }

    if (active_count > 1u ||
        ((world->active_order_id == 0u) != (active_count == 0u)))
        return false;
    if (world->active_order_id == 0u) {
        if (world->active_work_done != 0u ||
            world->active_work_required != 0u)
            return false;
    } else if (world->active_work_required == 0u ||
               world->active_work_done > world->active_work_required ||
               stronghold_build_queue_find(
                   &world->queue, world->active_order_id) == NULL) {
        return false;
    }

    for (uint32_t i = 0u; i < world->building_count; ++i) {
        const StrongholdCompletedBuilding *building = &world->buildings[i];
        if (building->order_id == 0u || building->work_required == 0u ||
            !tile_is_valid(building->target_tile))
            return false;
        for (uint32_t j = i + 1u; j < world->building_count; ++j) {
            if (world->buildings[j].order_id == building->order_id ||
                world->buildings[j].target_tile == building->target_tile)
                return false;
        }
    }
    return true;
}

StrongholdConstructionStatus stronghold_construction_init(
    StrongholdConstructionWorld *world,
    const uint32_t *resource_capacities,
    size_t capacity_count,
    uint16_t builder_count,
    uint32_t work_per_builder_tick)
{
    if (world == NULL || resource_capacities == NULL ||
        capacity_count != STRONGHOLD_ECONOMY_RESOURCE_SLOTS ||
        builder_count > STRONGHOLD_CONSTRUCTION_MAX_BUILDERS ||
        work_per_builder_tick == 0u)
        return STRONGHOLD_CONSTRUCTION_INVALID_ARGUMENT;

    memset(world, 0, sizeof(*world));
    if (stronghold_inventory_init(
            &world->inventory, resource_capacities, capacity_count) !=
        STRONGHOLD_ECONOMY_OK)
        return STRONGHOLD_CONSTRUCTION_INVALID_ARGUMENT;
    if (stronghold_build_queue_init(
            &world->queue, world->orders,
            STRONGHOLD_BUILD_QUEUE_MAX_ORDERS) != STRONGHOLD_BUILD_QUEUE_OK)
        return STRONGHOLD_CONSTRUCTION_INVALID_STATE;

    world->builder_count = builder_count;
    world->work_per_builder_tick = work_per_builder_tick;
    return STRONGHOLD_CONSTRUCTION_OK;
}

StrongholdConstructionStatus stronghold_construction_set_builder_count(
    StrongholdConstructionWorld *world, uint16_t builder_count)
{
    if (!stronghold_construction_validate(world) ||
        builder_count > STRONGHOLD_CONSTRUCTION_MAX_BUILDERS)
        return STRONGHOLD_CONSTRUCTION_INVALID_ARGUMENT;
    world->builder_count = builder_count;
    return STRONGHOLD_CONSTRUCTION_OK;
}

StrongholdConstructionStatus stronghold_construction_enqueue(
    StrongholdConstructionWorld *world,
    const StrongholdConstructionSpec *spec,
    StrongholdEconomyStatus *economy_status)
{
    if (economy_status != NULL)
        *economy_status = STRONGHOLD_ECONOMY_OK;
    if (!stronghold_construction_validate(world) || spec == NULL ||
        spec->order_id == 0u || spec->required_work == 0u ||
        !tile_is_valid(spec->target_tile) ||
        (spec->costs == NULL && spec->cost_count != 0u) ||
        spec->cost_count > STRONGHOLD_ECONOMY_RESOURCE_SLOTS)
        return STRONGHOLD_CONSTRUCTION_INVALID_ARGUMENT;

    if (world->building_count + pending_order_count(world) >=
        STRONGHOLD_CONSTRUCTION_MAX_BUILDINGS)
        return STRONGHOLD_CONSTRUCTION_CAPACITY_EXCEEDED;
    if (tile_is_reserved_or_built(world, spec->target_tile) ||
        stronghold_construction_find_building(world, spec->order_id) != NULL ||
        stronghold_build_queue_find(&world->queue, spec->order_id) != NULL)
        return STRONGHOLD_CONSTRUCTION_OCCUPIED_TILE;

    const StrongholdBuildOrderSpec order = {
        .order_id = spec->order_id,
        .blueprint_id = spec->blueprint_id,
        .target_tile = spec->target_tile,
        .rotation = spec->rotation,
        .costs = spec->costs,
        .cost_count = spec->cost_count
    };
    const StrongholdBuildQueueStatus status = stronghold_build_queue_enqueue(
        &world->queue, &world->inventory, &order, economy_status);
    if (status == STRONGHOLD_BUILD_QUEUE_ECONOMY_FAILURE)
        return STRONGHOLD_CONSTRUCTION_ECONOMY_FAILURE;
    if (status != STRONGHOLD_BUILD_QUEUE_OK)
        return STRONGHOLD_CONSTRUCTION_QUEUE_FAILURE;

    for (uint32_t i = 0u; i < world->queue.capacity; ++i) {
        if (world->orders[i].order_id == spec->order_id) {
            world->queued_work_required[i] = spec->required_work;
            return STRONGHOLD_CONSTRUCTION_OK;
        }
    }
    return STRONGHOLD_CONSTRUCTION_INVALID_STATE;
}

StrongholdConstructionStatus stronghold_construction_cancel(
    StrongholdConstructionWorld *world,
    uint32_t order_id,
    StrongholdEconomyStatus *economy_status)
{
    if (economy_status != NULL)
        *economy_status = STRONGHOLD_ECONOMY_OK;
    if (!stronghold_construction_validate(world) || order_id == 0u)
        return STRONGHOLD_CONSTRUCTION_INVALID_ARGUMENT;

    const StrongholdBuildQueueStatus status = stronghold_build_queue_cancel(
        &world->queue, &world->inventory, order_id, economy_status);
    if (status == STRONGHOLD_BUILD_QUEUE_ECONOMY_FAILURE)
        return STRONGHOLD_CONSTRUCTION_ECONOMY_FAILURE;
    if (status != STRONGHOLD_BUILD_QUEUE_OK)
        return STRONGHOLD_CONSTRUCTION_QUEUE_FAILURE;

    for (uint32_t i = 0u; i < world->queue.capacity; ++i) {
        if (world->orders[i].state == STRONGHOLD_BUILD_ORDER_FREE)
            world->queued_work_required[i] = 0u;
    }
    if (world->active_order_id == order_id) {
        world->active_order_id = 0u;
        world->active_work_done = 0u;
        world->active_work_required = 0u;
    }
    return STRONGHOLD_CONSTRUCTION_OK;
}

StrongholdConstructionStatus stronghold_construction_tick(
    StrongholdConstructionWorld *world)
{
    if (!stronghold_construction_validate(world))
        return STRONGHOLD_CONSTRUCTION_INVALID_STATE;

    if (world->active_order_id == 0u) {
        if (world->builder_count == 0u)
            return STRONGHOLD_CONSTRUCTION_NO_BUILDERS;
        uint32_t order_id = 0u;
        const StrongholdBuildQueueStatus started =
            stronghold_build_queue_start_next(&world->queue, &order_id);
        if (started == STRONGHOLD_BUILD_QUEUE_EMPTY)
            return STRONGHOLD_CONSTRUCTION_QUEUE_EMPTY;
        if (started != STRONGHOLD_BUILD_QUEUE_OK)
            return STRONGHOLD_CONSTRUCTION_QUEUE_FAILURE;

        for (uint32_t i = 0u; i < world->queue.capacity; ++i) {
            if (world->orders[i].order_id == order_id) {
                world->active_order_id = order_id;
                world->active_work_done = 0u;
                world->active_work_required = world->queued_work_required[i];
                return world->active_work_required != 0u
                    ? STRONGHOLD_CONSTRUCTION_OK
                    : STRONGHOLD_CONSTRUCTION_INVALID_STATE;
            }
        }
        return STRONGHOLD_CONSTRUCTION_INVALID_STATE;
    }

    if (world->builder_count == 0u)
        return STRONGHOLD_CONSTRUCTION_NO_BUILDERS;

    const uint64_t contribution =
        (uint64_t)world->builder_count * world->work_per_builder_tick;
    const uint64_t remaining =
        world->active_work_required - world->active_work_done;
    if (contribution >= remaining)
        world->active_work_done = world->active_work_required;
    else
        world->active_work_done += contribution;

    if (world->active_work_done < world->active_work_required)
        return STRONGHOLD_CONSTRUCTION_OK;

    const StrongholdBuildOrder *order =
        stronghold_build_queue_find(&world->queue, world->active_order_id);
    if (order == NULL || world->building_count >=
        STRONGHOLD_CONSTRUCTION_MAX_BUILDINGS)
        return STRONGHOLD_CONSTRUCTION_INVALID_STATE;

    const StrongholdCompletedBuilding completed = {
        .order_id = order->order_id,
        .blueprint_id = order->blueprint_id,
        .target_tile = order->target_tile,
        .rotation = order->rotation,
        .work_required = world->active_work_required
    };
    StrongholdEconomyStatus economy = STRONGHOLD_ECONOMY_OK;
    if (stronghold_build_queue_complete(
            &world->queue, &world->inventory, world->active_order_id,
            &economy) != STRONGHOLD_BUILD_QUEUE_OK)
        return STRONGHOLD_CONSTRUCTION_ECONOMY_FAILURE;

    world->buildings[world->building_count++] = completed;
    for (uint32_t i = 0u; i < world->queue.capacity; ++i) {
        if (world->orders[i].state == STRONGHOLD_BUILD_ORDER_FREE)
            world->queued_work_required[i] = 0u;
    }
    world->active_order_id = 0u;
    world->active_work_done = 0u;
    world->active_work_required = 0u;
    return STRONGHOLD_CONSTRUCTION_OK;
}
