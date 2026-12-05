#include "gameplay_dispatch.h"

static bool selection_valid(const StrongholdUnitSelection *selection)
{
    return selection != NULL &&
        (selection->ids != NULL || selection->capacity == 0u) &&
        selection->count <= selection->capacity;
}

static StrongholdSquadOrder selected_order(
    const StrongholdPadCommandOutput *command)
{
    if (command->attack_mode)
        return STRONGHOLD_SQUAD_ORDER_ATTACK;
    if (command->patrol_mode)
        return STRONGHOLD_SQUAD_ORDER_PATROL;
    return STRONGHOLD_SQUAD_ORDER_HOLD;
}

StrongholdGameplayDispatchStatus stronghold_gameplay_dispatch(
    const StrongholdGameplayHost *host,
    const StrongholdPadCommandOutput *command,
    StrongholdUnitSelection *selection,
    const StrongholdControlGroups *groups,
    const StrongholdUnitRoster *roster,
    uint8_t player_owner,
    uint32_t focus_tile,
    uint8_t build_rotation)
{
    if (command == NULL || !selection_valid(selection))
        return STRONGHOLD_DISPATCH_INVALID_ARGUMENT;

    /* Re-enforce cancel priority at the mutation boundary. */
    if ((command->actions & (STRONGHOLD_ACTION_CANCEL |
                             STRONGHOLD_ACTION_RESET)) != 0u)
        return STRONGHOLD_DISPATCH_CANCELLED;

    const uint32_t group_actions = command->actions &
        (STRONGHOLD_ACTION_GROUP_NEXT | STRONGHOLD_ACTION_GROUP_PREV);
    if (group_actions != 0u) {
        if (group_actions == (STRONGHOLD_ACTION_GROUP_NEXT |
                              STRONGHOLD_ACTION_GROUP_PREV) ||
            (command->actions & STRONGHOLD_ACTION_CONFIRM) != 0u)
            return STRONGHOLD_DISPATCH_AMBIGUOUS;
        if (groups == NULL || roster == NULL || command->selected_group < 1u ||
            command->selected_group > STRONGHOLD_CONTROL_GROUP_COUNT)
            return STRONGHOLD_DISPATCH_INVALID_ARGUMENT;
        if (!stronghold_unit_selection_select_group(
                selection, groups, roster,
                (uint8_t)(command->selected_group - 1u), player_owner)) {
            stronghold_unit_selection_clear(selection);
            return STRONGHOLD_DISPATCH_EMPTY_GROUP;
        }
        if (selection->count == 0u)
            return STRONGHOLD_DISPATCH_EMPTY_GROUP;
        return STRONGHOLD_DISPATCH_GROUP_SELECTED;
    }

    if ((command->actions & STRONGHOLD_ACTION_CONFIRM) == 0u)
        return STRONGHOLD_DISPATCH_NOOP;

    if (command->context == STRONGHOLD_PAD_CONTEXT_BUILD ||
        command->context == STRONGHOLD_PAD_CONTEXT_TEMPLATE) {
        if (command->template_kind == STRONGHOLD_TEMPLATE_NONE)
            return STRONGHOLD_DISPATCH_INVALID_ARGUMENT;
        if (host == NULL || host->place_build == NULL)
            return STRONGHOLD_DISPATCH_MISSING_HOST;
        return host->place_build(host->user, command->template_kind,
                                 focus_tile, build_rotation)
            ? STRONGHOLD_DISPATCH_BUILD_COMMITTED
            : STRONGHOLD_DISPATCH_BUILD_REJECTED;
    }

    if (command->context == STRONGHOLD_PAD_CONTEXT_SQUAD) {
        if (selection->count == 0u)
            return STRONGHOLD_DISPATCH_EMPTY_GROUP;
        if (host == NULL || host->issue_squad_order == NULL)
            return STRONGHOLD_DISPATCH_MISSING_HOST;
        return host->issue_squad_order(
            host->user, selection->ids, selection->count,
            focus_tile, selected_order(command))
            ? STRONGHOLD_DISPATCH_ORDER_ISSUED
            : STRONGHOLD_DISPATCH_ORDER_REJECTED;
    }

    return STRONGHOLD_DISPATCH_NOOP;
}
