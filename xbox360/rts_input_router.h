#ifndef STRONGHOLD_RTS_INPUT_ROUTER_H
#define STRONGHOLD_RTS_INPUT_ROUTER_H

#include <stdbool.h>
#include <stdint.h>

#include "gamepad_state.h"
#include "pad_commands.h"
#include "unit_selection.h"

/*
 * Bridges normalized XInput state to the existing selection/control-group
 * systems. This is an input/command adapter, not a game simulation or a
 * replacement for the original Stronghold command rules.
 */
typedef enum {
    STRONGHOLD_RTS_INPUT_OK = 0,
    STRONGHOLD_RTS_INPUT_INVALID_ARGUMENT,
    STRONGHOLD_RTS_INPUT_INVALID_SELECTION,
    STRONGHOLD_RTS_INPUT_INVALID_ROSTER,
    STRONGHOLD_RTS_INPUT_FOCUS_UNAVAILABLE,
    STRONGHOLD_RTS_INPUT_SELECTION_FAILED,
    STRONGHOLD_RTS_INPUT_GROUPS_UNAVAILABLE,
    STRONGHOLD_RTS_INPUT_GROUP_OPERATION_FAILED
} StrongholdRtsInputStatus;

typedef struct {
    StrongholdGamepadState gamepad;
    StrongholdPadCommands commands;
} StrongholdRtsInputRouter;

typedef struct {
    const StrongholdGamepadSample *sample;
    const StrongholdUnitRoster *roster;
    StrongholdUnitSelection *selection;
    StrongholdControlGroups *groups;
    uint32_t now_ms;
    uint32_t viewport_width;
    uint32_t viewport_height;
    int32_t cursor_speed_fp;
    int32_t camera_speed_fp;
    int32_t camera_max_x_fp;
    int32_t camera_max_y_fp;
    uint8_t owner;
    uint32_t focused_unit_id;
    bool focused_unit_valid;
} StrongholdRtsInputFrame;

typedef struct {
    /* Semantic input intents, including locally applied selection/group actions. */
    uint32_t input_actions;
    uint8_t squad_slot;
    uint8_t radial_choice;
    uint32_t selected_unit_count;
    bool selection_applied;
    StrongholdRtsInputStatus status;
} StrongholdRtsInputResult;

void stronghold_rts_input_reset(StrongholdRtsInputRouter *router);

/*
 * Call once per simulation/input frame. Button edges and cursor/camera values
 * are updated first; local select/group actions are then applied by the
 * existing bounded selection/group modules. Confirm and radial choices
 * remain output intents for a verified game-command adapter to interpret.
 *
 * A failed local action is consumed for that frame and reported in status;
 * it is not replayed on the next frame. No allocation, I/O or global state.
 */
StrongholdRtsInputStatus stronghold_rts_input_update(
    StrongholdRtsInputRouter *router,
    const StrongholdRtsInputFrame *frame,
    StrongholdRtsInputResult *result);

#endif
