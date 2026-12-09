#ifndef STRONGHOLD_NATIVE_GAMEPLAY_BRIDGE_H
#define STRONGHOLD_NATIVE_GAMEPLAY_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

#include "gamepad_state.h"
#include "pad_commands.h"

typedef struct {
    void *context;
    /* Called once per simulation tick; host owns world/camera scale calibration. */
    bool (*camera_tick)(void *context, int32_t camera_x_fp, int32_t camera_y_fp,
        uint8_t zoom_level, int16_t fine_zoom_axis_q1000, bool boost);
    /* Cursor is viewport-relative 16.16; host resolves it against its real MAP/world. */
    bool (*focus_tick)(void *context, int32_t cursor_x_fp, int32_t cursor_y_fp);
    /* Center the real game camera on the current viewport-relative cursor. */
    bool (*center_camera)(void *context, int32_t cursor_x_fp, int32_t cursor_y_fp);
    bool (*menu_actions)(void *context, uint32_t actions);
    bool (*build_actions)(void *context, uint32_t actions,
        StrongholdBuildCategory category, StrongholdTemplateKind template_kind);
    bool (*squad_actions)(void *context, uint32_t actions,
        uint8_t group, uint8_t type_slot, bool patrol, bool attack);
    bool (*context_actions)(void *context, uint32_t actions,
        StrongholdPadContext context_state);
    bool (*cancel)(void *context);
    bool (*reset)(void *context);
} StrongholdNativeGameplayHost;

typedef struct {
    uint32_t delivered_actions;
    uint32_t unsupported_actions;
    uint32_t failed_actions;
    bool camera_delivered;
    bool focus_delivered;
    bool camera_unsupported;
    bool focus_unsupported;
    bool camera_failed;
    bool focus_failed;
} StrongholdNativeGameplayDispatch;

typedef enum {
    STRONGHOLD_NATIVE_BRIDGE_OK = 0,
    STRONGHOLD_NATIVE_BRIDGE_INVALID_ARGUMENT,
    STRONGHOLD_NATIVE_BRIDGE_PARTIAL
} StrongholdNativeGameplayBridgeStatus;

/*
 * Dispatches controller intents to callbacks supplied by the actual game host.
 * This module deliberately does not invent original Stronghold engine entry
 * points, building IDs, costs, unit handles, or world-coordinate conversions.
 * Missing callbacks are reported as unsupported and are never silently treated
 * as successful gameplay operations.
 */
StrongholdNativeGameplayBridgeStatus stronghold_native_gameplay_dispatch(
    const StrongholdGamepadState *pad,
    const StrongholdPadCommandOutput *commands,
    const StrongholdNativeGameplayHost *host,
    StrongholdNativeGameplayDispatch *result);

#endif
