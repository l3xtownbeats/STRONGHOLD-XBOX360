#include "rts_input_dispatch.h"
#include <assert.h>
#include <stdio.h>

static void test_rectangle_type_cycle_and_groups(void)
{
    const uint32_t ids[] = {10u, 11u, 12u, 13u, 14u, 15u};
    const uint16_t xs[] = {5u, 7u, 8u, 9u, 6u, 30u};
    const uint16_t ys[] = {5u, 7u, 8u, 9u, 6u, 30u};
    const uint16_t types[] = {1u, 1u, 2u, 1u, 1u, 2u};
    const uint8_t owners[] = {1u, 1u, 1u, 2u, 1u, 1u};
    const uint8_t alive[] = {1u, 1u, 1u, 1u, 0u, 1u};
    const StrongholdUnitRoster roster = {ids, xs, ys, types, owners, alive, 6u};
    uint32_t selected[6] = {0};
    StrongholdUnitSelection selection = {selected, 6u, 0u};
    uint32_t group_storage[STRONGHOLD_CONTROL_GROUP_COUNT * 6u] = {0};
    StrongholdControlGroups groups = {0};
    assert(stronghold_control_groups_init(&groups, group_storage, 24u, 6u));

    StrongholdRtsInputDispatcher dispatcher = {0};
    assert(stronghold_rts_input_dispatcher_init(
        &dispatcher, &selection, &groups, &roster, 1u, 10u));
    StrongholdGamepadState pad = {0};
    StrongholdPadCommandOutput commands = {0};
    StrongholdRtsInputResult result = {0};

    pad.held = STRONGHOLD_PAD_A | STRONGHOLD_PAD_LT;
    commands.actions = STRONGHOLD_ACTION_RECT_SELECT;
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 5u, 5u, &result));
    assert(result.drag_active && result.handled_actions == STRONGHOLD_ACTION_RECT_SELECT);
    assert(selection.count == 0u);

    commands = (StrongholdPadCommandOutput){0};
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 8u, 8u, &result));
    assert(result.drag_active && result.drag_x1 == 8u && result.drag_y1 == 8u);
    assert(selection.count == 0u);

    pad.held = STRONGHOLD_PAD_LT;
    pad.released = STRONGHOLD_PAD_A;
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 9u, 9u, &result));
    assert(result.selection_committed && result.selection_changed && !result.drag_active);
    assert(selection.count == 3u);
    assert(selected[0] == 10u && selected[1] == 11u && selected[2] == 12u);
    assert(result.focused_unit_id == 10u);

    commands.actions = STRONGHOLD_ACTION_CYCLE_UNIT;
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 9u, 9u, &result));
    assert(result.focus_changed && result.focused_unit_id == 11u);

    commands.actions = STRONGHOLD_ACTION_SELECT_TYPE;
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 9u, 9u, &result));
    assert(result.selection_changed && selection.count == 2u);
    assert(selected[0] == 10u && selected[1] == 11u);
    assert(result.focused_unit_id == 11u);

    commands.actions = STRONGHOLD_ACTION_SQUAD_ASSIGN;
    commands.squad_slot = 2u;
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 9u, 9u, &result));
    assert(result.assigned_group_slot == 2u);
    const uint32_t *group_ids = NULL;
    size_t group_count = 0u;
    assert(stronghold_control_groups_get(&groups, 1u, &group_ids, &group_count));
    assert(group_count == 2u && group_ids[0] == 10u && group_ids[1] == 11u);

    stronghold_unit_selection_clear(&selection);
    commands.actions = STRONGHOLD_ACTION_SQUAD_SELECT;
    commands.squad_slot = 2u;
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 9u, 9u, &result));
    assert(result.selected_group_slot == 2u && selection.count == 2u);
    assert(selected[0] == 10u && selected[1] == 11u);
}

static void test_forwarded_actions_and_atomic_failure(void)
{
    const uint32_t ids[] = {1u, 2u};
    const uint16_t xs[] = {2u, 3u}, ys[] = {2u, 3u}, types[] = {1u, 1u};
    const uint8_t owners[] = {1u, 1u}, alive[] = {1u, 1u};
    const StrongholdUnitRoster roster = {ids, xs, ys, types, owners, alive, 2u};
    uint32_t selected[1] = {77u};
    StrongholdUnitSelection selection = {selected, 1u, 1u};
    uint32_t group_storage[4] = {0};
    StrongholdControlGroups groups = {0};
    assert(stronghold_control_groups_init(&groups, group_storage, 4u, 1u));
    const uint32_t initial[] = {77u};
    assert(stronghold_control_groups_assign(&groups, 0u, initial, 1u));

    StrongholdRtsInputDispatcher dispatcher = {0};
    assert(stronghold_rts_input_dispatcher_init(
        &dispatcher, &selection, &groups, &roster, 1u, 999u));
    assert(dispatcher.focused_unit_id == 0u);

    StrongholdGamepadState pad = {0};
    StrongholdPadCommandOutput commands = {
        .actions = STRONGHOLD_ACTION_CONFIRM | STRONGHOLD_ACTION_RADIAL_OPEN |
                   STRONGHOLD_ACTION_RADIAL_CHOICE | STRONGHOLD_ACTION_ZOOM
    };
    StrongholdRtsInputResult result = {0};
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 0u, 0u, &result));
    assert(result.forwarded_actions == commands.actions && result.handled_actions == 0u);

    pad.held = STRONGHOLD_PAD_A | STRONGHOLD_PAD_LT;
    commands.actions = STRONGHOLD_ACTION_RECT_SELECT;
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 0u, 0u, &result));
    commands.actions = 0u;
    pad.held = 0u;
    pad.released = STRONGHOLD_PAD_A;
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 4u, 4u, &result));
    assert(result.selection_committed);
    assert(result.status == STRONGHOLD_RTS_INPUT_SELECTION_FAILED);
    assert(selection.count == 1u && selected[0] == 77u);
}

static void test_raw_xbox_pad_to_world_selection_path(void)
{
    const uint32_t ids[] = {21u, 22u, 23u};
    const uint16_t xs[] = {4u, 5u, 20u}, ys[] = {4u, 5u, 20u};
    const uint16_t types[] = {1u, 1u, 2u};
    const uint8_t owners[] = {1u, 1u, 1u}, alive[] = {1u, 1u, 1u};
    const StrongholdUnitRoster roster = {ids, xs, ys, types, owners, alive, 3u};
    uint32_t selected[3] = {0};
    StrongholdUnitSelection selection = {selected, 3u, 0u};
    uint32_t group_storage[12] = {0};
    StrongholdControlGroups groups = {0};
    assert(stronghold_control_groups_init(&groups, group_storage, 12u, 3u));

    StrongholdRtsInputDispatcher dispatcher = {0};
    assert(stronghold_rts_input_dispatcher_init(
        &dispatcher, &selection, &groups, &roster, 1u, 0u));
    StrongholdGamepadState pad = {0};
    StrongholdGamepadSample sample = {0};
    StrongholdPadCommands command_state = {0};
    StrongholdPadCommandOutput commands = {0};
    StrongholdRtsInputResult result = {0};

    sample.buttons = (uint16_t)STRONGHOLD_PAD_A;
    sample.left_trigger = 255u;
    stronghold_gamepad_update(&pad, &sample, 1280u, 720u,
                              4 << 16, 3 << 16, 100 << 16, 100 << 16);
    stronghold_pad_commands_update(&command_state, &pad, 100u, 0u, &sample, &commands);
    assert(commands.actions == STRONGHOLD_ACTION_RECT_SELECT);
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 4u, 4u, &result));
    assert(result.drag_active && selection.count == 0u);

    sample.left_x = 18000;
    stronghold_gamepad_update(&pad, &sample, 1280u, 720u,
                              4 << 16, 3 << 16, 100 << 16, 100 << 16);
    stronghold_pad_commands_update(&command_state, &pad, 120u, 0u, &sample, &commands);
    assert(commands.actions == 0u);
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 5u, 5u, &result));
    assert(result.drag_active && selection.count == 0u);

    sample.buttons = 0u;
    sample.left_x = 0;
    stronghold_gamepad_update(&pad, &sample, 1280u, 720u,
                              4 << 16, 3 << 16, 100 << 16, 100 << 16);
    stronghold_pad_commands_update(&command_state, &pad, 140u, 0u, &sample, &commands);
    assert(commands.actions == 0u);
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 5u, 5u, &result));
    assert(result.selection_committed && selection.count == 2u);
    assert(selected[0] == 21u && selected[1] == 22u);

    sample.right_trigger = 255u;
    stronghold_gamepad_update(&pad, &sample, 1280u, 720u,
                              4 << 16, 3 << 16, 100 << 16, 100 << 16);
    stronghold_pad_commands_update(&command_state, &pad, 160u,
                                   (uint32_t)selection.count, &sample, &commands);
    assert(commands.actions == STRONGHOLD_ACTION_CYCLE_UNIT);
    assert(stronghold_rts_input_dispatch(&dispatcher, &pad, &commands, 5u, 5u, &result));
    assert(result.focused_unit_id == 22u);
}

int main(void)
{
    test_rectangle_type_cycle_and_groups();
    test_forwarded_actions_and_atomic_failure();
    test_raw_xbox_pad_to_world_selection_path();
    puts("PASS: native pad sample -> gesture -> RTS selection/group dispatcher");
    return 0;
}
