#ifndef STRONGHOLD_VALIDATED_BUILD_ORDER_H
#define STRONGHOLD_VALIDATED_BUILD_ORDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "build_order_queue.h"
#include "placement_feedback.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef bool (*StrongholdBuildCostLookupFn)(
    void *context,
    uint16_t blueprint_id,
    const StrongholdResourceAmount **costs,
    size_t *cost_count);

typedef enum {
    STRONGHOLD_VALIDATED_BUILD_OK = 0,
    STRONGHOLD_VALIDATED_BUILD_INVALID_ARGUMENT,
    STRONGHOLD_VALIDATED_BUILD_PLACEMENT_REJECTED,
    STRONGHOLD_VALIDATED_BUILD_NOT_STABLE,
    STRONGHOLD_VALIDATED_BUILD_COSTS_UNAVAILABLE,
    STRONGHOLD_VALIDATED_BUILD_QUEUE_REJECTED
} StrongholdValidatedBuildStatus;

typedef struct {
    StrongholdValidatedBuildStatus status;
    StrongholdPlacementResult placement;
    StrongholdBuildQueueStatus queue_status;
    StrongholdEconomyStatus economy_status;
} StrongholdValidatedBuildResult;

/*
 * Enqueue a placement only after the authoritative placement callback says
 * VALID and the same query has remained stable for 18 frames. Costs must come
 * from a version-verified rules table. Queue enqueue reserves them atomically.
 *
 * This does NOT create the building: the simulation must revalidate placement
 * at worker-start/commit time before construction is actually instantiated.
 */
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
    uint16_t stable_frames);

#ifdef __cplusplus
}
#endif
#endif
