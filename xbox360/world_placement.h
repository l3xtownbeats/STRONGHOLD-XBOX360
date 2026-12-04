#ifndef STRONGHOLD_WORLD_PLACEMENT_H
#define STRONGHOLD_WORLD_PLACEMENT_H

#include <stdbool.h>
#include <stdint.h>

#include "map_tiles.h"

enum {
    STRONGHOLD_PLACEMENT_READY_FRAMES = 18
};

typedef struct {
    uint32_t blueprint_id;
    uint32_t serialized_tile;
    uint32_t world_revision;
    uint8_t rotation;
} StrongholdPlacementCandidate;

typedef enum {
    STRONGHOLD_ENGINE_PLACEMENT_VALID = 0,
    STRONGHOLD_ENGINE_PLACEMENT_BLOCKED,
    STRONGHOLD_ENGINE_PLACEMENT_UNAVAILABLE
} StrongholdEnginePlacementState;

typedef struct {
    StrongholdEnginePlacementState state;
    uint16_t reason_id;
} StrongholdEnginePlacementResult;

typedef StrongholdEnginePlacementResult (*StrongholdValidatePlacementFn)(
    void *context,
    const StrongholdPlacementCandidate *candidate);

typedef bool (*StrongholdCommitPlacementFn)(
    void *context,
    const StrongholdPlacementCandidate *candidate,
    uint16_t *failure_reason_id);

typedef struct {
    void *context;
    StrongholdValidatePlacementFn validate;
    StrongholdCommitPlacementFn commit;
} StrongholdPlacementOps;

typedef enum {
    STRONGHOLD_PREVIEW_NEUTRAL = 0,
    STRONGHOLD_PREVIEW_BLOCKED,
    STRONGHOLD_PREVIEW_WAITING,
    STRONGHOLD_PREVIEW_READY,
    STRONGHOLD_PREVIEW_ENGINE_UNAVAILABLE
} StrongholdPlacementPreviewState;

typedef struct {
    StrongholdPlacementPreviewState state;
    uint16_t stable_frames;
    uint16_t reason_id;
} StrongholdPlacementPreview;

typedef enum {
    STRONGHOLD_COMMIT_NOT_READY = 0,
    STRONGHOLD_COMMIT_ENGINE_UNAVAILABLE,
    STRONGHOLD_COMMIT_REVALIDATION_BLOCKED,
    STRONGHOLD_COMMIT_REJECTED,
    STRONGHOLD_COMMIT_SUCCEEDED
} StrongholdPlacementCommitStatus;

typedef struct {
    bool has_candidate;
    StrongholdPlacementCandidate candidate;
    bool has_last_frame;
    uint64_t last_frame;
    uint16_t stable_frames;
} StrongholdPlacementGate;

void stronghold_placement_gate_reset(StrongholdPlacementGate *gate);

/* Call once per simulation frame after resolving the candidate and world revision. */
StrongholdPlacementPreview stronghold_placement_update(
    StrongholdPlacementGate *gate,
    uint64_t simulation_frame,
    const StrongholdPlacementCandidate *candidate,
    const StrongholdPlacementOps *ops);

/* Call only for an A-button rising edge; validation is repeated on this frame. */
StrongholdPlacementCommitStatus stronghold_placement_try_commit(
    StrongholdPlacementGate *gate,
    uint64_t simulation_frame,
    const StrongholdPlacementCandidate *candidate,
    const StrongholdPlacementOps *ops,
    uint16_t *reason_id);

#endif
