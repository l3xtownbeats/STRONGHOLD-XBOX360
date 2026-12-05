#include "rts_input_router.h"

#include <assert.h>
#include <stdio.h>

static StrongholdRtsInputFrame base_frame(
    const StrongholdGamepadSample *sample,
    const StrongholdUnitRoster *roster,
    StrongholdUnitSelection *selection,
    StrongholdControlGroups *groups)
{
    StrongholdRtsInputFrame frame = {0};
    frame.sample = sample;
    frame.roster = roster;
    frame.selection = selection;
    frame.groups = groups;
    frame.viewport_width = 1280u;
    frame.viewport_height = 720u;
    frame.cursor_speed_fp = 65536;
    frame.camera_speed_fp = 65536;
    frame.camera_max_x_fp = 100 * 65536;
    frame.camera_max_y_fp = 100 * 65536;
    frame.owner = 1u;
    frame.focused_unit_valid = true;
    frame.focused_unit_id = 10u;
    return frame;
}

static void test_double_tap_selects_friendly_type(void)
{
    const uint32_t ids[] = {10u, 11u, 12u, 13u};
    const uint16_t xs[] = {1u, 2u, 3u, 4u};
    const uint16_t ys[] = {1u, 2u, 3u, 4u};
    const uint16_t types[] = {7u, 7u, 7u, 8u};
    const uint8_t owners[] = {1u, 1u, 2u, 1u};
    const uint8_t alive[] = {1u, 1u, 1u, 0u};
    const StrongholdUnitRoster roster = {
        ids, xs, ys, types, owners, alive, 4u
    };
    uint32_t selected_ids[4] = {0u};
    StrongholdUnitSelection selection = {selected_ids, 4u, 0u};
    StrongholdControlGroups groups = {0};
    StrongholdGamepadSample sample = {0};
    StrongholdRtsInputRouter router;
    StrongholdRtsInputResult result;
    stronghold_rts_input_reset(&router);
    StrongholdRtsInputFrame frame = base_frame(
        &sample, &roster, &selection, &groups);

    sample.buttons = STRONGHOLD_PAD_A;
    frame.now_ms = 100u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    assert((result.input_actions & STRONGHOLD_ACTION_CONFIRM) != 0u);
    assert(selection.count == 0u);

    sample.buttons = 0u;
    frame.now_ms = 140u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);

    sample.buttons = STRONGHOLD_PAD_A;
    frame.now_ms = 220u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    assert((result.input_actions & STRONGHOLD_ACTION_SELECT_TYPE) != 0u);
    assert(result.selection_applied);
    assert(selection.count == 2u);
    assert(selected_ids[0] == 10u && selected_ids[1] == 11u);
}

static void test_squad_hold_assign_and_tap_select(void)
{
    const uint32_t ids[] = {1u, 2u, 3u};
    const uint16_t xs[] = {1u, 2u, 3u};
    const uint16_t ys[] = {1u, 2u, 3u};
    const uint16_t types[] = {1u, 1u, 2u};
    const uint8_t owners[] = {1u, 1u, 2u};
    const uint8_t alive[] = {1u, 1u, 1u};
    const StrongholdUnitRoster roster = {ids, xs, ys, types, owners, alive, 3u};
    uint32_t selected_ids[3] = {1u, 2u, 0u};
    StrongholdUnitSelection selection = {selected_ids, 3u, 2u};
    uint32_t group_storage[4u * 3u] = {0u};
    StrongholdControlGroups groups = {0};
    assert(stronghold_control_groups_init(&groups, group_storage, 12u, 3u));

    StrongholdGamepadSample sample = {0};
    StrongholdRtsInputRouter router;
    StrongholdRtsInputResult result;
    stronghold_rts_input_reset(&router);
    StrongholdRtsInputFrame frame = base_frame(
        &sample, &roster, &selection, &groups);

    sample.buttons = STRONGHOLD_PAD_DPAD_UP;
    frame.now_ms = 1000u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    assert(result.input_actions == 0u);

    frame.now_ms = 1450u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    assert((result.input_actions & STRONGHOLD_ACTION_SQUAD_ASSIGN) != 0u);
    assert(result.squad_slot == 1u);

    sample.buttons = 0u;
    frame.now_ms = 1470u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    stronghold_unit_selection_clear(&selection);
    assert(selection.count == 0u);

    sample.buttons = STRONGHOLD_PAD_DPAD_UP;
    frame.now_ms = 1500u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    sample.buttons = 0u;
    frame.now_ms = 1600u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    assert((result.input_actions & STRONGHOLD_ACTION_SQUAD_SELECT) != 0u);
    assert(result.selection_applied);
    assert(selection.count == 2u);
    assert(selected_ids[0] == 1u && selected_ids[1] == 2u);
}

static void test_missing_focus_and_groups_fail_closed(void)
{
    const uint32_t ids[] = {10u};
    const uint16_t xs[] = {1u};
    const uint16_t ys[] = {1u};
    const uint16_t types[] = {1u};
    const uint8_t owners[] = {1u};
    const uint8_t alive[] = {1u};
    const StrongholdUnitRoster roster = {ids, xs, ys, types, owners, alive, 1u};
    uint32_t selected_ids[1] = {10u};
    StrongholdUnitSelection selection = {selected_ids, 1u, 1u};
    StrongholdGamepadSample sample = {0};
    StrongholdRtsInputRouter router;
    StrongholdRtsInputResult result;
    stronghold_rts_input_reset(&router);
    StrongholdRtsInputFrame frame = base_frame(
        &sample, &roster, &selection, NULL);
    frame.focused_unit_valid = false;

    sample.buttons = STRONGHOLD_PAD_A;
    frame.now_ms = 10u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    sample.buttons = 0u;
    frame.now_ms = 20u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    sample.buttons = STRONGHOLD_PAD_A;
    frame.now_ms = 30u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_FOCUS_UNAVAILABLE);
    assert(selection.count == 1u && selected_ids[0] == 10u);

    stronghold_rts_input_reset(&router);
    frame.focused_unit_valid = true;
    sample.buttons = STRONGHOLD_PAD_DPAD_UP;
    frame.now_ms = 1000u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_OK);
    frame.now_ms = 1450u;
    assert(stronghold_rts_input_update(&router, &frame, &result) == STRONGHOLD_RTS_INPUT_GROUPS_UNAVAILABLE);
    assert(selection.count == 1u && selected_ids[0] == 10u);
}

int main(void)
{
    test_double_tap_selects_friendly_type();
    test_squad_hold_assign_and_tap_select();
    test_missing_focus_and_groups_fail_closed();
    puts("PASS: gamepad edge-to-selection/control-group bridge and fail-closed routing");
    return 0;
}
