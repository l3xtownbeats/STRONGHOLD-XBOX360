#include "unit_selection.h"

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

static bool selection_valid(const StrongholdUnitSelection *selection)
{
    return selection != NULL &&
        (selection->capacity == 0u || selection->ids != NULL) &&
        selection->count <= selection->capacity;
}

static size_t find_unit(
    const StrongholdUnitRoster *roster,
    uint32_t unit_id)
{
    for (size_t i = 0u; i < roster->count; ++i) {
        if (roster->ids[i] == unit_id)
            return i;
    }
    return roster->count;
}

void stronghold_unit_selection_clear(StrongholdUnitSelection *selection)
{
    if (selection != NULL && selection->count <= selection->capacity)
        selection->count = 0u;
}

bool stronghold_unit_selection_contains(
    const StrongholdUnitSelection *selection,
    uint32_t unit_id)
{
    if (!selection_valid(selection))
        return false;
    for (size_t i = 0u; i < selection->count; ++i) {
        if (selection->ids[i] == unit_id)
            return true;
    }
    return false;
}

bool stronghold_unit_selection_rectangle(
    StrongholdUnitSelection *selection,
    const StrongholdUnitRoster *roster,
    uint8_t owner,
    uint16_t x0,
    uint16_t y0,
    uint16_t x1,
    uint16_t y1)
{
    if (!selection_valid(selection) || !roster_valid(roster))
        return false;

    const uint16_t min_x = x0 < x1 ? x0 : x1;
    const uint16_t max_x = x0 < x1 ? x1 : x0;
    const uint16_t min_y = y0 < y1 ? y0 : y1;
    const uint16_t max_y = y0 < y1 ? y1 : y0;
    size_t selected_count = 0u;

    for (size_t i = 0u; i < roster->count; ++i) {
        if (roster->alive[i] != 0u && roster->owners[i] == owner &&
            roster->tile_x[i] >= min_x && roster->tile_x[i] <= max_x &&
            roster->tile_y[i] >= min_y && roster->tile_y[i] <= max_y)
            ++selected_count;
    }
    if (selected_count > selection->capacity)
        return false;

    size_t out = 0u;
    for (size_t i = 0u; i < roster->count; ++i) {
        if (roster->alive[i] != 0u && roster->owners[i] == owner &&
            roster->tile_x[i] >= min_x && roster->tile_x[i] <= max_x &&
            roster->tile_y[i] >= min_y && roster->tile_y[i] <= max_y)
            selection->ids[out++] = roster->ids[i];
    }
    selection->count = out;
    return true;
}

bool stronghold_unit_selection_type(
    StrongholdUnitSelection *selection,
    const StrongholdUnitRoster *roster,
    uint8_t owner,
    uint32_t focused_unit_id)
{
    if (!selection_valid(selection) || !roster_valid(roster))
        return false;

    const size_t focused = find_unit(roster, focused_unit_id);
    if (focused == roster->count || roster->alive[focused] == 0u ||
        roster->owners[focused] != owner)
        return false;

    const uint16_t type_id = roster->type_ids[focused];
    size_t selected_count = 0u;
    for (size_t i = 0u; i < roster->count; ++i) {
        if (roster->alive[i] != 0u && roster->owners[i] == owner &&
            roster->type_ids[i] == type_id)
            ++selected_count;
    }
    if (selected_count > selection->capacity)
        return false;

    size_t out = 0u;
    for (size_t i = 0u; i < roster->count; ++i) {
        if (roster->alive[i] != 0u && roster->owners[i] == owner &&
            roster->type_ids[i] == type_id)
            selection->ids[out++] = roster->ids[i];
    }
    selection->count = out;
    return true;
}

bool stronghold_unit_selection_assign_group(
    const StrongholdUnitSelection *selection,
    StrongholdControlGroups *groups,
    uint8_t slot)
{
    if (!selection_valid(selection) || groups == NULL)
        return false;
    return stronghold_control_groups_assign(
        groups, slot, selection->ids, selection->count);
}

bool stronghold_unit_selection_select_group(
    StrongholdUnitSelection *selection,
    const StrongholdControlGroups *groups,
    const StrongholdUnitRoster *roster,
    uint8_t slot,
    uint8_t owner)
{
    if (!selection_valid(selection) || !roster_valid(roster) || groups == NULL)
        return false;

    const uint32_t *group_ids = NULL;
    size_t group_count = 0u;
    if (!stronghold_control_groups_get(groups, slot, &group_ids, &group_count))
        return false;

    size_t selected_count = 0u;
    for (size_t group_index = 0u; group_index < group_count; ++group_index) {
        const size_t unit_index = find_unit(roster, group_ids[group_index]);
        if (unit_index < roster->count &&
            roster->alive[unit_index] != 0u &&
            roster->owners[unit_index] == owner)
            ++selected_count;
    }
    if (selected_count > selection->capacity)
        return false;

    size_t out = 0u;
    for (size_t group_index = 0u; group_index < group_count; ++group_index) {
        const size_t unit_index = find_unit(roster, group_ids[group_index]);
        if (unit_index < roster->count &&
            roster->alive[unit_index] != 0u &&
            roster->owners[unit_index] == owner)
            selection->ids[out++] = group_ids[group_index];
    }
    selection->count = out;
    return true;
}
