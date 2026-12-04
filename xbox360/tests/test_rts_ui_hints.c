#include "rts_ui_hints.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_visibility_and_command_hint(void)
{
    StrongholdRtsInputState input = {0};
    StrongholdRtsHintState hint;
    StrongholdRtsWorldPoint focus = {.grid_x = 12, .grid_y = 34,
        .serialized_tile = 1234u, .valid = true};

    stronghold_rts_ui_hints_update(&input, &focus, NULL, NULL, &hint);
    assert(!hint.visible);
    assert(hint.message == STRONGHOLD_RTS_HINT_NONE);

    input.mode = STRONGHOLD_RTS_COMMAND;
    stronghold_rts_ui_hints_update(&input, &focus, NULL, NULL, &hint);
    assert(hint.visible);
    assert(hint.color == STRONGHOLD_RTS_HINT_WHITE);
    assert(hint.message == STRONGHOLD_RTS_HINT_COMMAND_TARGET);
    assert(hint.confirm_enabled);
}

static void test_build_hint_states(void)
{
    StrongholdRtsInputState input = {.mode = STRONGHOLD_RTS_BUILD};
    StrongholdRtsSimulation simulation = {
        .selected_blueprint_id = 77u,
        .selected_blueprint_valid = true,
        .build_preview_target_tile = 1234u,
        .build_preview_blueprint_id = 77u,
        .build_preview_tracking = true,
        .build_preview_stable_us = 150000u,
        .build_confirm_armed = false
    };
    StrongholdRtsWorldPoint focus = {
        .serialized_tile = 1234u,
        .valid = true
    };
    StrongholdRtsSimulationResult preview = {
        .status = STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED,
        .validation = STRONGHOLD_RTS_BUILD_VALID,
        .failed_tile = UINT32_MAX
    };
    StrongholdRtsHintState hint;

    stronghold_rts_ui_hints_update(
        &input, &focus, &preview, &simulation, &hint);
    assert(hint.visible);
    assert(hint.color == STRONGHOLD_RTS_HINT_YELLOW);
    assert(hint.message == STRONGHOLD_RTS_HINT_HOLD_STEADY);
    assert(!hint.confirm_enabled && !hint.preview_armed);
    assert(hint.stable_us == 150000u);
    assert(strcmp(stronghold_rts_ui_hint_text(hint.message),
                  "Удерживайте курсор на месте") == 0);

    simulation.build_preview_stable_us =
        STRONGHOLD_RTS_BUILD_CONFIRM_REQUIRED_US;
    simulation.build_confirm_armed = true;
    preview.status = STRONGHOLD_RTS_SIM_OK;
    stronghold_rts_ui_hints_update(
        &input, &focus, &preview, &simulation, &hint);
    assert(hint.color == STRONGHOLD_RTS_HINT_GREEN);
    assert(hint.message == STRONGHOLD_RTS_HINT_BUILD_READY);
    assert(hint.confirm_enabled && hint.preview_armed);

    /* A stale green result cannot survive a focus move to another tile. */
    focus.serialized_tile = 1235u;
    stronghold_rts_ui_hints_update(
        &input, &focus, &preview, &simulation, &hint);
    assert(hint.color == STRONGHOLD_RTS_HINT_YELLOW);
    assert(hint.message == STRONGHOLD_RTS_HINT_HOLD_STEADY);
    assert(!hint.confirm_enabled && !hint.preview_armed);
    focus.serialized_tile = 1234u;

    preview.status = STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED;
    preview.validation = STRONGHOLD_RTS_BUILD_WATER;
    preview.failed_tile = 456u;
    stronghold_rts_ui_hints_update(
        &input, &focus, &preview, &simulation, &hint);
    assert(hint.color == STRONGHOLD_RTS_HINT_RED);
    assert(hint.message == STRONGHOLD_RTS_HINT_WATER);
    assert(!hint.confirm_enabled && hint.failed_tile == 456u);

    preview.validation = STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN;
    stronghold_rts_ui_hints_update(
        &input, &focus, &preview, &simulation, &hint);
    assert(hint.color == STRONGHOLD_RTS_HINT_YELLOW);
    assert(hint.message == STRONGHOLD_RTS_HINT_MAP_DATA_UNKNOWN);

    preview.validation = STRONGHOLD_RTS_BUILD_UNKNOWN_FLAGS;
    stronghold_rts_ui_hints_update(
        &input, &focus, &preview, &simulation, &hint);
    assert(hint.color == STRONGHOLD_RTS_HINT_YELLOW);
    assert(hint.message == STRONGHOLD_RTS_HINT_UNKNOWN_FLAGS);
}

static void test_deterministic_ascii_frame_trace(void)
{
    StrongholdRtsInputState input = {
        .mode = STRONGHOLD_RTS_BUILD,
        .category = STRONGHOLD_RTS_FOOD,
        .selected_group = 2u
    };
    StrongholdRtsWorldPoint focus = {
        .grid_x = 128,
        .grid_y = 256,
        .serialized_tile = 40123u,
        .valid = true
    };
    StrongholdRtsSimulationResult preview = {
        .status = STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED,
        .validation = STRONGHOLD_RTS_BUILD_VALID,
        .failed_tile = UINT32_MAX
    };
    StrongholdRtsHintState hint = {
        .color = STRONGHOLD_RTS_HINT_YELLOW,
        .message = STRONGHOLD_RTS_HINT_HOLD_STEADY,
        .validation = STRONGHOLD_RTS_BUILD_VALID,
        .failed_tile = UINT32_MAX
    };
    char first[256], second[256];
    assert(stronghold_rts_ui_hints_format_trace(
        987654u, &input, &focus, &preview, &hint,
        first, sizeof(first)));
    assert(stronghold_rts_ui_hints_format_trace(
        987654u, &input, &focus, &preview, &hint,
        second, sizeof(second)));
    assert(strcmp(first, second) == 0);
    assert(strstr(first, "frame=987654") != NULL);
    assert(strstr(first, "validation=valid") != NULL);
    assert(strstr(first, "preview=confirm_not_armed") != NULL);

    assert(!stronghold_rts_ui_hints_format_trace(
        987654u, &input, &focus, &preview, &hint,
        first, 8u));
}

int main(void)
{
    test_visibility_and_command_hint();
    test_build_hint_states();
    test_deterministic_ascii_frame_trace();
    puts("RTS UI hints and trace tests: PASS");
    return 0;
}
