#ifndef STRONGHOLD_RTS_UI_HINTS_H
#define STRONGHOLD_RTS_UI_HINTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "rts_simulation.h"

typedef enum {
    STRONGHOLD_RTS_HINT_WHITE = 0,
    STRONGHOLD_RTS_HINT_GREEN,
    STRONGHOLD_RTS_HINT_RED,
    STRONGHOLD_RTS_HINT_YELLOW
} StrongholdRtsHintColor;

typedef enum {
    STRONGHOLD_RTS_HINT_NONE = 0,
    STRONGHOLD_RTS_HINT_COMMAND_TARGET,
    STRONGHOLD_RTS_HINT_SELECT_BUILDING,
    STRONGHOLD_RTS_HINT_HOLD_STEADY,
    STRONGHOLD_RTS_HINT_BUILD_READY,
    STRONGHOLD_RTS_HINT_OUTSIDE_MAP,
    STRONGHOLD_RTS_HINT_MAP_DATA_UNKNOWN,
    STRONGHOLD_RTS_HINT_WATER,
    STRONGHOLD_RTS_HINT_BLOCKED,
    STRONGHOLD_RTS_HINT_SLOPE,
    STRONGHOLD_RTS_HINT_OCCUPIED,
    STRONGHOLD_RTS_HINT_ENEMY_BUILDING,
    STRONGHOLD_RTS_HINT_ENEMY_TERRITORY,
    STRONGHOLD_RTS_HINT_UNKNOWN_FLAGS,
    STRONGHOLD_RTS_HINT_FOCUS_INACTIVE,
    STRONGHOLD_RTS_HINT_INVALID
} StrongholdRtsHintMessage;

typedef struct {
    StrongholdRtsHintColor color;
    StrongholdRtsHintMessage message;
    StrongholdRtsBuildValidation validation;
    uint32_t failed_tile;
    uint32_t stable_us;
    uint16_t pulse_intensity_q16;
    bool visible;
    bool confirm_enabled;
    bool preview_armed;
} StrongholdRtsHintState;

/* Pure presentation mapping; performs no rendering, allocation or logging. */
void stronghold_rts_ui_hints_update(
    const StrongholdRtsInputState *input,
    const StrongholdRtsWorldPoint *focus,
    const StrongholdRtsSimulationResult *preview_result,
    const StrongholdRtsSimulation *simulation,
    StrongholdRtsHintState *out);

const char *stronghold_rts_ui_hint_text(StrongholdRtsHintMessage message);

/*
 * Stable ASCII trace record for deterministic CI/replay logs. The caller owns
 * transport to XSDK/Nt logging and should buffer it outside the frame-critical
 * path. Returns false for invalid arguments or a truncated destination.
 */
bool stronghold_rts_ui_hints_format_trace(
    uint64_t frame_id,
    const StrongholdRtsInputState *input,
    const StrongholdRtsWorldPoint *focus,
    const StrongholdRtsSimulationResult *preview_result,
    const StrongholdRtsHintState *hint,
    char *buffer,
    size_t capacity);

#endif
