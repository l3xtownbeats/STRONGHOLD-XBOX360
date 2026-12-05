#include "placement_feedback.h"

#include <stddef.h>
#include <string.h>

static StrongholdPlacementResult unknown_result(void)
{
    StrongholdPlacementResult result;
    result.status = STRONGHOLD_PLACEMENT_UNKNOWN;
    result.reason = STRONGHOLD_PLACEMENT_REASON_UNAVAILABLE;
    return result;
}

static bool same_query(
    const StrongholdPlacementQuery *left,
    const StrongholdPlacementQuery *right)
{
    return left->blueprint_id == right->blueprint_id &&
        left->tile_x == right->tile_x &&
        left->tile_y == right->tile_y &&
        left->rotation == right->rotation;
}

StrongholdPlacementResult stronghold_placement_validate(
    StrongholdPlacementValidateFn validate,
    void *context,
    const StrongholdPlacementQuery *query)
{
    StrongholdPlacementResult result = unknown_result();
    if (validate == NULL || query == NULL)
        return result;

    if (!validate(context, query, &result))
        return unknown_result();

    if (result.status != STRONGHOLD_PLACEMENT_VALID &&
        result.status != STRONGHOLD_PLACEMENT_INVALID)
        return unknown_result();

    if (result.status == STRONGHOLD_PLACEMENT_VALID)
        result.reason = STRONGHOLD_PLACEMENT_REASON_NONE;
    else if (result.reason == STRONGHOLD_PLACEMENT_REASON_NONE)
        result.reason = STRONGHOLD_PLACEMENT_REASON_ENGINE_REJECTED;
    return result;
}

void stronghold_placement_stability_reset(
    StrongholdPlacementStability *stability)
{
    if (stability != NULL)
        memset(stability, 0, sizeof(*stability));
}

uint16_t stronghold_placement_stability_update(
    StrongholdPlacementStability *stability,
    const StrongholdPlacementQuery *query,
    const StrongholdPlacementResult *result)
{
    if (stability == NULL)
        return 0u;

    if (query == NULL || result == NULL ||
        result->status != STRONGHOLD_PLACEMENT_VALID) {
        stronghold_placement_stability_reset(stability);
        return 0u;
    }

    if (!stability->has_query ||
        !same_query(&stability->query, query)) {
        stability->query = *query;
        stability->has_query = true;
        stability->stable_frames = 1u;
        return stability->stable_frames;
    }

    if (stability->stable_frames != UINT16_MAX)
        ++stability->stable_frames;
    return stability->stable_frames;
}

void stronghold_placement_hint_update(
    const StrongholdPlacementResult *result,
    uint16_t stable_frames,
    bool build_mode,
    StrongholdPlacementHint *hint)
{
    if (hint == NULL)
        return;

    hint->kind = STRONGHOLD_HINT_NEUTRAL;
    hint->reason = STRONGHOLD_PLACEMENT_REASON_NONE;
    hint->stable_frames = stable_frames;
    hint->confirm_enabled = false;

    if (!build_mode)
        return;

    if (result == NULL ||
        result->status == STRONGHOLD_PLACEMENT_UNKNOWN) {
        hint->kind = STRONGHOLD_HINT_UNKNOWN;
        hint->reason = result != NULL
            ? result->reason
            : STRONGHOLD_PLACEMENT_REASON_UNAVAILABLE;
        return;
    }

    if (result->status == STRONGHOLD_PLACEMENT_INVALID) {
        hint->kind = STRONGHOLD_HINT_INVALID;
        hint->reason = result->reason;
        return;
    }

    if (result->status != STRONGHOLD_PLACEMENT_VALID) {
        hint->kind = STRONGHOLD_HINT_UNKNOWN;
        hint->reason = STRONGHOLD_PLACEMENT_REASON_UNAVAILABLE;
        return;
    }

    hint->kind = STRONGHOLD_HINT_VALID;
    hint->confirm_enabled =
        stable_frames >= STRONGHOLD_PLACEMENT_READY_FRAMES;
}

const char *stronghold_placement_reason_token(
    StrongholdPlacementReason reason)
{
    switch (reason) {
    case STRONGHOLD_PLACEMENT_REASON_NONE: return "placement.valid";
    case STRONGHOLD_PLACEMENT_REASON_WATER: return "placement.water";
    case STRONGHOLD_PLACEMENT_REASON_SLOPE: return "placement.slope";
    case STRONGHOLD_PLACEMENT_REASON_OCCUPIED: return "placement.occupied";
    case STRONGHOLD_PLACEMENT_REASON_OUT_OF_BOUNDS: return "placement.out_of_bounds";
    case STRONGHOLD_PLACEMENT_REASON_RESTRICTED: return "placement.restricted";
    case STRONGHOLD_PLACEMENT_REASON_ENGINE_REJECTED: return "placement.engine_rejected";
    case STRONGHOLD_PLACEMENT_REASON_UNAVAILABLE: return "placement.validation_unavailable";
    default: return "placement.unknown";
    }
}
