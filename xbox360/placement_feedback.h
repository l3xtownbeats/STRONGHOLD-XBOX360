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

/*
 * Adapter to the version-verified game placement validator.
 * Return false when the host cannot provide an authoritative result.
 * This module deliberately does not infer terrain, footprint, ownership,
 * costs, or placement rules from map-preview data.
 */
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

StrongholdPlacementResult stronghold_placement_validate(
    StrongholdPlacementValidateFn validate,
    void *context,
    const StrongholdPlacementQuery *query);

/*
 * stable_frames is supplied by the caller and must be reset to zero whenever
 * the tile, blueprint, rotation, or authoritative validation result changes.
 * Increment it only on consecutive simulation frames with the same VALID query.
 */
void stronghold_placement_hint_update(
    const StrongholdPlacementResult *result,
    uint16_t stable_frames,
    bool build_mode,
    StrongholdPlacementHint *hint);

/* Stable, locale-independent token for UI localization tables. */
const char *stronghold_placement_reason_token(
    StrongholdPlacementReason reason);

#ifdef __cplusplus
}
#endif
#endif
