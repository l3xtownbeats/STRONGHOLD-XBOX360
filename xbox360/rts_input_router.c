#include "rts_input_router.h"

static bool selection_valid(const StrongholdUnitSelection *selection)
{
    return selection != NULL &&
        selection->capacity <= STRONGHOLD_UNIT_ROSTER_MAX_UNITS &&
        selection->count <= selection->capacity &&
        (selection->capacity == 0u || selection->ids != NULL);
}

static bool roster_valid(const StrongholdUnitRoster *roster)
{
    if (roster == NULL || roster->count > STRONGHOLD_UNIT_ROSTER_MAX_UNITS)
        return false;
    if (roster->count == 0u)
        return true;
    return roster->ids != NULL && roster->tile_x != NULL &&
        roster->tile_y != NULL && roster->type_ids != NULL &&
        roster->owners != NULL && roster->alive != NULL;
}

void stronghold_rts_input_reset(StrongholdRtsInputRouter *router)
{
    if (router != NULL)
        *router = (StrongholdRtsInputRouter){0};
}

static void set_status(
    StrongholdRtsInputResult *result,
    StrongholdRtsInputStatus status)
{
    if (result->status == STRONGHOLD_RTS_INPUT_OK)
        result->status = status;
}

StrongholdRtsInputStatus stronghold_rts_input_update(
    StrongholdRtsInputRouter *router,
    const StrongholdRtsInputFrame *frame,
    StrongholdRtsInputResult *result)
{
    if (result == NULL)
        return STRONGHOLD_RTS_INPUT_INVALID_ARGUMENT;
    *result = (StrongholdRtsInputResult){0};

    if (router == NULL || frame == NULL || frame->sample == NULL ||
        frame->selection == NULL || frame->viewport_width == 0u ||
        frame->viewport_height == 0u)
        return result->status = STRONGHOLD_RTS_INPUT_INVALID_ARGUMENT;
    if (!selection_valid(frame->selection))
        return result->status = STRONGHOLD_RTS_INPUT_INVALID_SELECTION;

    stronghold_gamepad_update(
        &router->gamepad, frame->sample,
        frame->viewport_width, frame->viewport_height,
        frame->cursor_speed_fp, frame->camera_speed_fp,
        frame->camera_max_x_fp, frame->camera_max_y_fp);

    StrongholdPadCommandOutput commands = {0};
    stronghold_pad_commands_update(
        &router->commands, &router->gamepad, frame->now_ms,
        (uint32_t)frame->selection->count, frame->sample, &commands);

    result->input_actions = commands.actions;
    result->squad_slot = commands.squad_slot;
    result->radial_choice = commands.radial_choice;
    result->selected_unit_count = (uint32_t)frame->selection->count;

    if ((commands.actions & STRONGHOLD_ACTION_SELECT_TYPE) != 0u) {
        if (!frame->focused_unit_valid) {
            set_status(result, STRONGHOLD_RTS_INPUT_FOCUS_UNAVAILABLE);
        } else if (!roster_valid(frame->roster)) {
            set_status(result, STRONGHOLD_RTS_INPUT_INVALID_ROSTER);
        } else if (!stronghold_unit_selection_type(
                       frame->selection, frame->roster,
                       frame->owner, frame->focused_unit_id)) {
            set_status(result, STRONGHOLD_RTS_INPUT_SELECTION_FAILED);
        } else {
            result->selection_applied = true;
        }
    }

    if ((commands.actions & STRONGHOLD_ACTION_SQUAD_ASSIGN) != 0u) {
        if (commands.squad_slot == 0u ||
            commands.squad_slot > STRONGHOLD_CONTROL_GROUP_COUNT) {
            set_status(result, STRONGHOLD_RTS_INPUT_GROUP_OPERATION_FAILED);
        } else if (frame->groups == NULL) {
            set_status(result, STRONGHOLD_RTS_INPUT_GROUPS_UNAVAILABLE);
        } else if (!stronghold_unit_selection_assign_group(
                       frame->selection, frame->groups, commands.squad_slot - 1u)) {
            set_status(result, STRONGHOLD_RTS_INPUT_GROUP_OPERATION_FAILED);
        }
    }

    if ((commands.actions & STRONGHOLD_ACTION_SQUAD_SELECT) != 0u) {
        if (commands.squad_slot == 0u ||
            commands.squad_slot > STRONGHOLD_CONTROL_GROUP_COUNT) {
            set_status(result, STRONGHOLD_RTS_INPUT_GROUP_OPERATION_FAILED);
        } else if (frame->groups == NULL) {
            set_status(result, STRONGHOLD_RTS_INPUT_GROUPS_UNAVAILABLE);
        } else if (!roster_valid(frame->roster)) {
            set_status(result, STRONGHOLD_RTS_INPUT_INVALID_ROSTER);
        } else if (!stronghold_unit_selection_select_group(
                       frame->selection, frame->groups, frame->roster,
                       commands.squad_slot - 1u, frame->owner)) {
            set_status(result, STRONGHOLD_RTS_INPUT_GROUP_OPERATION_FAILED);
        } else {
            result->selection_applied = true;
        }
    }

    result->selected_unit_count = (uint32_t)frame->selection->count;
    return result->status;
}
