#include "gamepad_config.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_defaults_and_rebind_without_conflicts(void)
{
    StrongholdGamepadConfig config;
    stronghold_gamepad_config_defaults(&config);
    assert(stronghold_gamepad_config_valid(&config));
    assert(config.left_deadzone_percent == 8u);
    assert(config.right_deadzone_percent == 12u);
    assert(config.cursor_sensitivity_percent == 100u);
    assert(config.camera_sensitivity_percent == 100u);

    /* Rebinding A to the physical X button swaps X onto A's old button.
     * There is never a duplicated or ambiguous binding. */
    assert(stronghold_gamepad_config_rebind(
        &config, STRONGHOLD_GAMEPAD_BIND_A, STRONGHOLD_GAMEPAD_BIND_X));
    assert(config.binding[STRONGHOLD_GAMEPAD_BIND_A] ==
        STRONGHOLD_GAMEPAD_BIND_X);
    assert(config.binding[STRONGHOLD_GAMEPAD_BIND_X] ==
        STRONGHOLD_GAMEPAD_BIND_A);
    assert(stronghold_gamepad_config_valid(&config));
    assert(!stronghold_gamepad_config_rebind(
        &config, (StrongholdGamepadBinding)99, 0u));
    assert(!stronghold_gamepad_config_rebind(
        &config, STRONGHOLD_GAMEPAD_BIND_A, 99u));
}

static void test_apply_maps_buttons_and_axes(void)
{
    StrongholdGamepadConfig config;
    stronghold_gamepad_config_defaults(&config);
    config.invert_cursor_y = true;
    config.invert_camera_y = true;
    assert(stronghold_gamepad_config_rebind(
        &config, STRONGHOLD_GAMEPAD_BIND_A, STRONGHOLD_GAMEPAD_BIND_X));

    const StrongholdGamepadSample physical = {
        .left_y = 12345,
        .right_y = -23456,
        .buttons = STRONGHOLD_PAD_X | STRONGHOLD_PAD_RB,
        .left_trigger = 77u,
        .right_trigger = 188u
    };
    StrongholdGamepadSample logical;
    assert(stronghold_gamepad_config_apply(&config, &physical, &logical));
    assert((logical.buttons & STRONGHOLD_PAD_A) != 0u);
    assert((logical.buttons & STRONGHOLD_PAD_X) == 0u);
    assert((logical.buttons & STRONGHOLD_PAD_RB) != 0u);
    assert(logical.left_y == -12345);
    assert(logical.right_y == 23456);
    assert(logical.left_trigger == physical.left_trigger);
    assert(logical.right_trigger == physical.right_trigger);

    /* Applying a mapping in-place is also safe for platform integrations. */
    StrongholdGamepadSample in_place = physical;
    assert(stronghold_gamepad_config_apply(&config, &in_place, &in_place));
    assert(in_place.buttons == logical.buttons);
    assert(in_place.left_y == logical.left_y);
}

static void test_sensitivity_and_profile_round_trip(void)
{
    StrongholdGamepadConfig config, decoded;
    uint8_t blob[STRONGHOLD_GAMEPAD_CONFIG_BLOB_BYTES];
    stronghold_gamepad_config_defaults(&config);
    config.cursor_sensitivity_percent = 150u;
    config.camera_sensitivity_percent = 75u;
    config.left_deadzone_percent = 10u;
    config.right_deadzone_percent = 15u;
    config.precision_cursor_percent = 25u;
    config.invert_cursor_y = true;

    assert(stronghold_gamepad_config_cursor_speed(&config, 1000) == 1500);
    assert(stronghold_gamepad_config_camera_speed(&config, 1000) == 750);
    assert(stronghold_gamepad_config_encode(&config, blob));
    memset(&decoded, 0, sizeof(decoded));
    assert(stronghold_gamepad_config_decode(blob, sizeof(blob), &decoded));
    assert(decoded.cursor_sensitivity_percent == 150u);
    assert(decoded.camera_sensitivity_percent == 75u);
    assert(decoded.left_deadzone_percent == 10u);
    assert(decoded.right_deadzone_percent == 15u);
    assert(decoded.precision_cursor_percent == 25u);
    assert(decoded.invert_cursor_y);

    blob[17] ^= 0x01u;
    assert(!stronghold_gamepad_config_decode(blob, sizeof(blob), &decoded));
    assert(!stronghold_gamepad_config_decode(blob, sizeof(blob) - 1u, &decoded));
    assert(!stronghold_gamepad_config_encode(&config, NULL));
}

int main(void)
{
    test_defaults_and_rebind_without_conflicts();
    test_apply_maps_buttons_and_axes();
    test_sensitivity_and_profile_round_trip();
    puts("PASS: gamepad defaults, conflict-free rebind, axes, sensitivity and profile integrity");
    return 0;
}
