#include "rts_input_dispatch.h"
#include <stddef.h>

#define RTS_HANDLED_ACTIONS ( \
    STRONGHOLD_ACTION_RECT_SELECT | STRONGHOLD_ACTION_SELECT_TYPE | \
    STRONGHOLD_ACTION_SQUAD_SELECT | STRONGHOLD_ACTION_SQUAD_ASSIGN | \
    STRONGHOLD_ACTION_CYCLE_UNIT)

static void record_status(StrongholdRtsInputResult *result, StrongholdRtsInputStatus status)
{
    if (result->status == STRONGHOLD_RTS_INPUT_OK)
        result->status = status;
}

static bool roster_has_live_owned_unit(
    const StrongholdUnitRoster *roster, uint8_t owner, uint32_t unit_id)
{
    if (roster == NULL || roster->count == 0u ||
        roster->count > STRONGHOLD_UNIT_ROSTER_MAX_UNITS ||
        roster->ids == NULL || roster->owners == NULL || roster->alive == NULL)
        return false;
    for (size_t i = 0u; i < roster->count; ++i) {
        if (roster->ids[i] == unit_id && roster->owners[i] == owner &&
            roster->alive[i] != 0u)
            return true;
    }
    return false;
}

static void update_focus(
    StrongholdRtsInputDispatcher *d, uint32_t next, StrongholdRtsInputResult *r)
{
    if (d->focused_unit_id != next) {
        d->focused_unit_id = next;
        r->focus_changed = true;
    }
    r->focused_unit_id = d->focused_unit_id;
}

static void focus_first_selected(
    StrongholdRtsInputDispatcher *d, StrongholdRtsInputResult *r)
{
    uint32_t next = 0u;
    for (size_t i = 0u; i < d->selection->count; ++i) {
        const uint32_t candidate = d->selection->ids[i];
        if (roster_has_live_owned_unit(d->roster, d->local_owner, candidate)) {
            next = candidate;
            break;
        }
    }
    update_focus(d, next, r);
}

static void commit_rectangle(
    StrongholdRtsInputDispatcher *d, StrongholdRtsInputResult *r)
{
    const bool ok = stronghold_unit_selection_rectangle(
        d->selection, d->roster, d->local_owner,
        d->drag_start_x, d->drag_start_y, d->drag_end_x, d->drag_end_y);
    d->drag_active = false;
    r->drag_active = false;
    r->selection_committed = true;
    r->handled_actions |= STRONGHOLD_ACTION_RECT_SELECT;
    if (!ok) {
        record_status(r, STRONGHOLD_RTS_INPUT_SELECTION_FAILED);
        return;
    }
    r->selection_changed = true;
    focus_first_selected(d, r);
}

static void cycle_focus(
    StrongholdRtsInputDispatcher *d, StrongholdRtsInputResult *r)
{
    const StrongholdUnitSelection *s = d->selection;
    if (s->count == 0u) {
        record_status(r, STRONGHOLD_RTS_INPUT_EMPTY_SELECTION);
        return;
    }
    size_t current = s->count;
    for (size_t i = 0u; i < s->count; ++i) {
        if (s->ids[i] == d->focused_unit_id) {
            current = i;
            break;
        }
    }
    if (current == s->count) {
        for (size_t i = 0u; i < s->count; ++i) {
            if (roster_has_live_owned_unit(d->roster, d->local_owner, s->ids[i])) {
                update_focus(d, s->ids[i], r);
                return;
            }
        }
    } else {
        for (size_t step = 1u; step <= s->count; ++step) {
            const size_t i = (current + step) % s->count;
            if (roster_has_live_owned_unit(d->roster, d->local_owner, s->ids[i])) {
                update_focus(d, s->ids[i], r);
                return;
            }
        }
    }
    record_status(r, STRONGHOLD_RTS_INPUT_FOCUS_NOT_FOUND);
}

bool stronghold_rts_input_dispatcher_init(
    StrongholdRtsInputDispatcher *d,
    StrongholdUnitSelection *selection,
    StrongholdControlGroups *groups,
    const StrongholdUnitRoster *roster,
    uint8_t owner,
    uint32_t initial_focus)
{
    if (d == NULL || selection == NULL || groups == NULL || roster == NULL ||
        roster->count > STRONGHOLD_UNIT_ROSTER_MAX_UNITS ||
        (roster->count != 0u &&
         (roster->ids == NULL || roster->tile_x == NULL || roster->tile_y == NULL ||
          roster->type_ids == NULL || roster->owners == NULL || roster->alive == NULL)) ||
        selection->count > selection->capacity ||
        (selection->capacity != 0u && selection->ids == NULL))
        return false;
    *d = (StrongholdRtsInputDispatcher){
        .selection = selection, .groups = groups, .roster = roster,
        .local_owner = owner,
        .focused_unit_id = roster_has_live_owned_unit(roster, owner, initial_focus)
            ? initial_focus : 0u
    };
    return true;
}

bool stronghold_rts_input_dispatch(
    StrongholdRtsInputDispatcher *d,
    const StrongholdGamepadState *pad,
    const StrongholdPadCommandOutput *commands,
    uint16_t cursor_x,
    uint16_t cursor_y,
    StrongholdRtsInputResult *r)
{
    if (r == NULL)
        return false;
    *r = (StrongholdRtsInputResult){0};
    if (d == NULL || d->selection == NULL || d->groups == NULL ||
        d->roster == NULL || pad == NULL || commands == NULL ||
        d->selection->count > d->selection->capacity ||
        (d->selection->capacity != 0u && d->selection->ids == NULL))
        return false;

    r->status = STRONGHOLD_RTS_INPUT_OK;
    r->forwarded_actions = commands->actions & ~RTS_HANDLED_ACTIONS;
    r->focused_unit_id = d->focused_unit_id;

    if (d->drag_active) {
        d->drag_end_x = cursor_x;
        d->drag_end_y = cursor_y;
        if ((pad->held & (STRONGHOLD_PAD_A | STRONGHOLD_PAD_LT)) ==
            (STRONGHOLD_PAD_A | STRONGHOLD_PAD_LT)) {
            r->drag_active = true;
        } else {
            commit_rectangle(d, r);
        }
    }

    if ((commands->actions & STRONGHOLD_ACTION_RECT_SELECT) != 0u) {
        r->handled_actions |= STRONGHOLD_ACTION_RECT_SELECT;
        if (!d->drag_active &&
            (pad->held & (STRONGHOLD_PAD_A | STRONGHOLD_PAD_LT)) ==
                (STRONGHOLD_PAD_A | STRONGHOLD_PAD_LT)) {
            d->drag_start_x = cursor_x;
            d->drag_start_y = cursor_y;
            d->drag_end_x = cursor_x;
            d->drag_end_y = cursor_y;
            d->drag_active = true;
            r->drag_active = true;
        } else if (!d->drag_active) {
            record_status(r, STRONGHOLD_RTS_INPUT_SELECTION_FAILED);
        }
    }

    if ((commands->actions & STRONGHOLD_ACTION_SELECT_TYPE) != 0u) {
        r->handled_actions |= STRONGHOLD_ACTION_SELECT_TYPE;
        if (!roster_has_live_owned_unit(d->roster, d->local_owner, d->focused_unit_id)) {
            record_status(r, STRONGHOLD_RTS_INPUT_FOCUS_NOT_FOUND);
        } else if (!stronghold_unit_selection_type(
                       d->selection, d->roster, d->local_owner, d->focused_unit_id)) {
            record_status(r, STRONGHOLD_RTS_INPUT_SELECTION_FAILED);
        } else {
            r->selection_changed = true;
            r->focused_unit_id = d->focused_unit_id;
        }
    }

    if ((commands->actions & STRONGHOLD_ACTION_SQUAD_ASSIGN) != 0u) {
        r->handled_actions |= STRONGHOLD_ACTION_SQUAD_ASSIGN;
        const uint8_t slot = commands->squad_slot;
        if (d->selection->count == 0u) {
            record_status(r, STRONGHOLD_RTS_INPUT_EMPTY_SELECTION);
        } else if (slot == 0u || slot > STRONGHOLD_CONTROL_GROUP_COUNT ||
                   !stronghold_unit_selection_assign_group(
                       d->selection, d->groups, (uint8_t)(slot - 1u))) {
            record_status(r, STRONGHOLD_RTS_INPUT_GROUP_FAILED);
        } else {
            r->assigned_group_slot = slot;
        }
    }

    if ((commands->actions & STRONGHOLD_ACTION_SQUAD_SELECT) != 0u) {
        r->handled_actions |= STRONGHOLD_ACTION_SQUAD_SELECT;
        const uint8_t slot = commands->squad_slot;
        if (slot == 0u || slot > STRONGHOLD_CONTROL_GROUP_COUNT ||
            !stronghold_unit_selection_select_group(
                d->selection, d->groups, d->roster,
                (uint8_t)(slot - 1u), d->local_owner)) {
            record_status(r, STRONGHOLD_RTS_INPUT_GROUP_FAILED);
        } else {
            r->selected_group_slot = slot;
            r->selection_changed = true;
            focus_first_selected(d, r);
        }
    }

    if ((commands->actions & STRONGHOLD_ACTION_CYCLE_UNIT) != 0u) {
        r->handled_actions |= STRONGHOLD_ACTION_CYCLE_UNIT;
        cycle_focus(d, r);
    }

    r->drag_x0 = d->drag_start_x;
    r->drag_y0 = d->drag_start_y;
    r->drag_x1 = d->drag_end_x;
    r->drag_y1 = d->drag_end_y;
    r->drag_active = d->drag_active;
    r->focused_unit_id = d->focused_unit_id;
    return true;
}
