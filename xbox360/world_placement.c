#include "world_placement.h"

#include <stddef.h>
#include <string.h>

static bool candidate_valid(const StrongholdPlacementCandidate *candidate)
{
    return candidate != NULL && candidate->blueprint_id != 0u &&
        candidate->serialized_tile < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT;
}

static bool candidate_equal(
    const StrongholdPlacementCandidate *left,
    const StrongholdPlacementCandidate *right)
{
    return left != NULL && right != NULL &&
        left->blueprint_id == right->blueprint_id &&
        left->serialized_tile == right->serialized_tile &&
        left->world_revision == right->world_revision &&
        left->rotation == right->rotation;
}

static StrongholdEnginePlacementResult validate_candidate(
    const StrongholdPlacementCandidate *candidate,
    const StrongholdPlacementOps *ops)
{
    StrongholdEnginePlacementResult result = {
        STRONGHOLD_ENGINE_PLACEMENT_UNAVAILABLE, 0u
    };
    if (!candidate_valid(candidate)) {
        result.state = STRONGHOLD_ENGINE_PLACEMENT_BLOCKED;
        return result;
    }
    if (ops == NULL || ops->validate == NULL)
        return result;

    result = ops->validate(ops->context, candidate);
    if (result.state != STRONGHOLD_ENGINE_PLACEMENT_VALID &&
        result.state != STRONGHOLD_ENGINE_PLACEMENT_BLOCKED &&
        result.state != STRONGHOLD_ENGINE_PLACEMENT_UNAVAILABLE) {
        result.state = STRONGHOLD_ENGINE_PLACEMENT_UNAVAILABLE;
        result.reason_id = 0u;
    }
    return result;
}

void stronghold_placement_gate_reset(StrongholdPlacementGate *gate)
{
    if (gate != NULL)
        memset(gate, 0, sizeof(*gate));
}

StrongholdPlacementPreview stronghold_placement_update(
    StrongholdPlacementGate *gate,
    uint64_t simulation_frame,
    const StrongholdPlacementCandidate *candidate,
    const StrongholdPlacementOps *ops)
{
    StrongholdPlacementPreview preview = {
        STRONGHOLD_PREVIEW_NEUTRAL, 0u, 0u
    };
    if (gate == NULL)
        return preview;

    if (!candidate_valid(candidate)) {
        stronghold_placement_gate_reset(gate);
        preview.state = STRONGHOLD_PREVIEW_BLOCKED;
        return preview;
    }

    const StrongholdEnginePlacementResult validation =
        validate_candidate(candidate, ops);
    if (validation.state == STRONGHOLD_ENGINE_PLACEMENT_UNAVAILABLE) {
        stronghold_placement_gate_reset(gate);
        preview.state = STRONGHOLD_PREVIEW_ENGINE_UNAVAILABLE;
        preview.reason_id = validation.reason_id;
        return preview;
    }
    if (validation.state == STRONGHOLD_ENGINE_PLACEMENT_BLOCKED) {
        stronghold_placement_gate_reset(gate);
        preview.state = STRONGHOLD_PREVIEW_BLOCKED;
        preview.reason_id = validation.reason_id;
        return preview;
    }

    const bool same_candidate = gate->has_candidate &&
        candidate_equal(&gate->candidate, candidate);
    const bool next_frame = gate->has_last_frame &&
        gate->last_frame != UINT64_MAX &&
        simulation_frame == gate->last_frame + 1u;

    if (same_candidate && next_frame) {
        if (gate->stable_frames < STRONGHOLD_PLACEMENT_READY_FRAMES)
            ++gate->stable_frames;
    } else {
        gate->stable_frames = 1u;
    }

    gate->has_candidate = true;
    gate->candidate = *candidate;
    gate->has_last_frame = true;
    gate->last_frame = simulation_frame;

    preview.stable_frames = gate->stable_frames;
    preview.state = gate->stable_frames >= STRONGHOLD_PLACEMENT_READY_FRAMES
        ? STRONGHOLD_PREVIEW_READY : STRONGHOLD_PREVIEW_WAITING;
    return preview;
}

StrongholdPlacementCommitStatus stronghold_placement_try_commit(
    StrongholdPlacementGate *gate,
    uint64_t simulation_frame,
    const StrongholdPlacementCandidate *candidate,
    const StrongholdPlacementOps *ops,
    uint16_t *reason_id)
{
    if (reason_id != NULL)
        *reason_id = 0u;
    if (gate == NULL)
        return STRONGHOLD_COMMIT_NOT_READY;
    if (!candidate_valid(candidate)) {
        stronghold_placement_gate_reset(gate);
        return STRONGHOLD_COMMIT_NOT_READY;
    }
    if (!gate->has_candidate || !gate->has_last_frame)
        return STRONGHOLD_COMMIT_NOT_READY;
    if (!candidate_equal(&gate->candidate, candidate)) {
        stronghold_placement_gate_reset(gate);
        return STRONGHOLD_COMMIT_NOT_READY;
    }
    if (gate->stable_frames < STRONGHOLD_PLACEMENT_READY_FRAMES ||
        gate->last_frame != simulation_frame)
        return STRONGHOLD_COMMIT_NOT_READY;

    if (ops == NULL || ops->validate == NULL || ops->commit == NULL) {
        stronghold_placement_gate_reset(gate);
        return STRONGHOLD_COMMIT_ENGINE_UNAVAILABLE;
    }

    const StrongholdEnginePlacementResult validation =
        validate_candidate(candidate, ops);
    if (validation.state == STRONGHOLD_ENGINE_PLACEMENT_UNAVAILABLE) {
        stronghold_placement_gate_reset(gate);
        if (reason_id != NULL)
            *reason_id = validation.reason_id;
        return STRONGHOLD_COMMIT_ENGINE_UNAVAILABLE;
    }
    if (validation.state != STRONGHOLD_ENGINE_PLACEMENT_VALID) {
        stronghold_placement_gate_reset(gate);
        if (reason_id != NULL)
            *reason_id = validation.reason_id;
        return STRONGHOLD_COMMIT_REVALIDATION_BLOCKED;
    }

    uint16_t commit_reason = 0u;
    const bool committed = ops->commit(
        ops->context, candidate, &commit_reason);
    stronghold_placement_gate_reset(gate);
    if (!committed) {
        if (reason_id != NULL)
            *reason_id = commit_reason;
        return STRONGHOLD_COMMIT_REJECTED;
    }
    return STRONGHOLD_COMMIT_SUCCEEDED;
}
