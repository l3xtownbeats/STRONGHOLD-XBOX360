#ifndef STRONGHOLD_PLACEMENT_FEEDBACK_H
#define STRONGHOLD_PLACEMENT_FEEDBACK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    STRONGHOLD_PLACEMENT_UNKNOWN = 0,
    STRONGHOLD_PLACEMENT_VALID,
    STRONGHOLD_PLACEMENT_INVALID
} StrongholdPlacementStatus;

typedef enum {
    STRONGHOLD_PLACEMENT_REASON_NONE = 0,
    STRONGHOLD_PLACEMENT_REASON_WATER,
    STRONGHOLD_PLACEMENT_REASON_SLOPE,
    STRONGHOLD_PLACEMENT_REASON_OCCUPIED,
    STRONGHOLD_PLACEMENT_REASON_OUT_OF_BOUNDS,
    STRONGHOLD_PLACEMENT_REASON_RESTRICTED,
    STRONGHOLD_PLACEMENT_REASON_ENGINE_REJECTED,
    STRONGHOLD_PLACEMENT_REASON_UNAVAILABLE
} StrongholdPlacementReason;

typedef struct {
    uint16_t blueprint_id;
    uint16_t tile_x;
    uint16_t tile_y;
    uint8_t rotation;
} StrongholdPlacementQuery;

typedef struct {
    StrongholdPlacementStatus status;
    StrongholdPlacementReason reason;
} StrongholdPlacementResult;

/* Adapter to the version-verified original-game placement validator. */
typedef bool (*StrongholdPlacementValidateFn)(
    void *context,
    const StrongholdPlacementQuery *query,
    StrongholdPlacementResult *result);

typedef enum {
    STRONGHOLD_HINT_NEUTRAL = 0,
    STRONGHOLD_HINT_VALID,
    STRONGHOLD_HINT_INVALID,
    STRONGHOLD_HINT_UNKNOWN
} StrongholdHintKind;

typedef struct {
    StrongholdHintKind kind;
    StrongholdPlacementReason reason;
    uint16_t stable_frames;
    bool confirm_enabled;
} StrongholdPlacementHint;

enum { STRONGHOLD_PLACEMENT_READY_FRAMES = 18 };

typedef struct {
    bool has_query;
    StrongholdPlacementQuery query;
    uint16_t stable_frames;
} StrongholdPlacementStability;

StrongholdPlacementResult stronghold_placement_validate(
    StrongholdPlacementValidateFn validate,
    void *context,
    const StrongholdPlacementQuery *query);

/*
 * Call exactly once per simulation frame. Counts only consecutive VALID
 * results for an identical blueprint/tile/rotation query. Any invalid,
 * unknown, or missing result resets the gate. Saturates at UINT16_MAX.
 */
void stronghold_placement_stability_reset(
    StrongholdPlacementStability *stability);
uint16_t stronghold_placement_stability_update(
    StrongholdPlacementStability *stability,
    const StrongholdPlacementQuery *query,
    const StrongholdPlacementResult *result);

/* stable_frames should come from the stability tracker above. */
void stronghold_placement_hint_update(
    const StrongholdPlacementResult *result,
    uint16_t stable_frames,
    bool build_mode,
    StrongholdPlacementHint *hint);

const char *stronghold_placement_reason_token(
    StrongholdPlacementReason reason);

#ifdef __cplusplus
}
#endif
#endif
