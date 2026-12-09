#include "validated_build_order.h"

#include <string.h>

#include "map_tiles.h"

static StrongholdValidatedBuildResult result_init(void)
{
    StrongholdValidatedBuildResult result;
    memset(&result, 0, sizeof(result));
    result.status = STRONGHOLD_VALIDATED_BUILD_INVALID_ARGUMENT;
    result.placement.status = STRONGHOLD_PLACEMENT_UNKNOWN;
    result.placement.reason = STRONGHOLD_PLACEMENT_REASON_UNAVAILABLE;
    result.queue_status = STRONGHOLD_BUILD_QUEUE_INVALID_ARGUMENT;
    result.economy_status = STRONGHOLD_ECONOMY_INVALID_ARGUMENT;
    return result;
}

StrongholdValidatedBuildResult stronghold_validated_build_enqueue(
    StrongholdPlacementValidateFn validate,
    void *validate_context,
    StrongholdBuildCostLookupFn lookup_costs,
    void *cost_context,
    StrongholdBuildOrderQueue *queue,
    StrongholdInventory *inventory,
    uint32_t order_id,
    const StrongholdPlacementQuery *query,
    uint32_t target_tile,
    uint16_t stable_frames)
{
    StrongholdValidatedBuildResult result = result_init();
    if (validate == NULL || lookup_costs == NULL || queue == NULL ||
        inventory == NULL || order_id == 0u || query == NULL ||
        query->blueprint_id == 0u)
        return result;

    StrongholdMapTilePosition position;
    if (!stronghold_map_tile_position(target_tile, &position) ||
        position.tile_x != query->tile_x ||
        position.tile_y != query->tile_y)
        return result;

    result.placement = stronghold_placement_validate(
        validate, validate_context, query);
    if (result.placement.status != STRONGHOLD_PLACEMENT_VALID) {
        result.status = STRONGHOLD_VALIDATED_BUILD_PLACEMENT_REJECTED;
        return result;
    }

    if (stable_frames < STRONGHOLD_PLACEMENT_READY_FRAMES) {
        result.status = STRONGHOLD_VALIDATED_BUILD_NOT_STABLE;
        return result;
    }

    const StrongholdResourceAmount *costs = NULL;
    size_t cost_count = 0u;
    if (!lookup_costs(cost_context, query->blueprint_id, &costs, &cost_count) ||
        (costs == NULL && cost_count != 0u) ||
        cost_count > STRONGHOLD_ECONOMY_RESOURCE_SLOTS) {
        result.status = STRONGHOLD_VALIDATED_BUILD_COSTS_UNAVAILABLE;
        return result;
    }

    const StrongholdBuildOrderSpec spec = {
        .order_id = order_id,
        .blueprint_id = query->blueprint_id,
        .target_tile = target_tile,
        .rotation = query->rotation,
        .costs = costs,
        .cost_count = cost_count
    };
    result.queue_status = stronghold_build_queue_enqueue(
        queue, inventory, &spec, &result.economy_status);
    if (result.queue_status != STRONGHOLD_BUILD_QUEUE_OK) {
        result.status = STRONGHOLD_VALIDATED_BUILD_QUEUE_REJECTED;
        return result;
    }

    result.status = STRONGHOLD_VALIDATED_BUILD_OK;
    return result;
}
