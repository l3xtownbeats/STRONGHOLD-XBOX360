#ifndef STRONGHOLD_RTS_INPUT_DISPATCH_H
#define STRONGHOLD_RTS_INPUT_DISPATCH_H
#include <stdbool.h>
#include <stdint.h>
#include "control_groups.h"
#include "gamepad_state.h"
#include "pad_commands.h"
#include "unit_selection.h"

typedef enum {
    STRONGHOLD_RTS_INPUT_OK = 0,
    STRONGHOLD_RTS_INPUT_EMPTY_SELECTION,
    STRONGHOLD_RTS_INPUT_SELECTION_FAILED,
    STRONGHOLD_RTS_INPUT_GROUP_FAILED,
    STRONGHOLD_RTS_INPUT_FOCUS_NOT_FOUND
} StrongholdRtsInputStatus;

typedef struct {
    StrongholdUnitSelection *selection;
    StrongholdControlGroups *groups;
    const StrongholdUnitRoster *roster;
    uint8_t local_owner;
    uint32_t focused_unit_id;
    uint16_t drag_start_x, drag_start_y, drag_end_x, drag_end_y;
    bool drag_active;
} StrongholdRtsInputDispatcher;

typedef struct {
    uint32_t handled_actions, forwarded_actions;
    StrongholdRtsInputStatus status;
    uint32_t focused_unit_id;
    uint8_t selected_group_slot, assigned_group_slot;
    uint16_t drag_x0, drag_y0, drag_x1, drag_y1;
    bool drag_active, selection_committed, selection_changed, focus_changed;
} StrongholdRtsInputResult;

/* World tile coordinates are supplied by the caller; no screen/map projection
   is guessed here. Slots are 1..4 at the pad boundary and 0..3 in the group API.
   LT+A begins a drag and release of either button commits the selection. */
bool stronghold_rts_input_dispatcher_init(
    StrongholdRtsInputDispatcher *dispatcher,
    StrongholdUnitSelection *selection,
    StrongholdControlGroups *groups,
    const StrongholdUnitRoster *roster,
    uint8_t local_owner,
    uint32_t initial_focused_unit_id);

/* Call once per game-logic input frame after gamepad and pad-command updates. */
bool stronghold_rts_input_dispatch(
    StrongholdRtsInputDispatcher *dispatcher,
    const StrongholdGamepadState *pad,
    const StrongholdPadCommandOutput *commands,
    uint16_t cursor_tile_x,
    uint16_t cursor_tile_y,
    StrongholdRtsInputResult *result);
#endif
