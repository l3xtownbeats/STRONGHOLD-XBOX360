#ifndef STRONGHOLD_GAMEPAD_CONFIG_H
#define STRONGHOLD_GAMEPAD_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "gamepad_state.h"

enum {
    STRONGHOLD_GAMEPAD_BINDING_COUNT = 14,
    STRONGHOLD_GAMEPAD_CONFIG_BLOB_BYTES = 32
};

typedef enum {
    STRONGHOLD_GAMEPAD_BIND_A = 0,
    STRONGHOLD_GAMEPAD_BIND_B,
    STRONGHOLD_GAMEPAD_BIND_X,
    STRONGHOLD_GAMEPAD_BIND_Y,
    STRONGHOLD_GAMEPAD_BIND_START,
    STRONGHOLD_GAMEPAD_BIND_BACK,
    STRONGHOLD_GAMEPAD_BIND_L3,
    STRONGHOLD_GAMEPAD_BIND_R3,
    STRONGHOLD_GAMEPAD_BIND_LB,
    STRONGHOLD_GAMEPAD_BIND_RB,
    STRONGHOLD_GAMEPAD_BIND_DPAD_UP,
    STRONGHOLD_GAMEPAD_BIND_DPAD_DOWN,
    STRONGHOLD_GAMEPAD_BIND_DPAD_LEFT,
    STRONGHOLD_GAMEPAD_BIND_DPAD_RIGHT
} StrongholdGamepadBinding;

typedef struct {
    /* Logical action -> physical button index. Always a permutation:
     * two actions can never accidentally share one physical button. */
    uint8_t binding[STRONGHOLD_GAMEPAD_BINDING_COUNT];
    uint8_t left_deadzone_percent;
    uint8_t right_deadzone_percent;
    uint8_t cursor_sensitivity_percent;
    uint8_t camera_sensitivity_percent;
    uint8_t precision_cursor_percent;
    bool invert_cursor_y;
    bool invert_camera_y;
} StrongholdGamepadConfig;

void stronghold_gamepad_config_defaults(StrongholdGamepadConfig *config);
bool stronghold_gamepad_config_valid(const StrongholdGamepadConfig *config);
bool stronghold_gamepad_config_rebind(
    StrongholdGamepadConfig *config,
    StrongholdGamepadBinding action,
    uint8_t physical_button_index);
bool stronghold_gamepad_config_apply(
    const StrongholdGamepadConfig *config,
    const StrongholdGamepadSample *physical,
    StrongholdGamepadSample *logical);
int32_t stronghold_gamepad_config_cursor_speed(
    const StrongholdGamepadConfig *config, int32_t base_speed_fp);
int32_t stronghold_gamepad_config_camera_speed(
    const StrongholdGamepadConfig *config, int32_t base_speed_fp);

/* Fixed, versioned 32-byte little-endian profile with FNV-1a integrity check. */
bool stronghold_gamepad_config_encode(
    const StrongholdGamepadConfig *config,
    uint8_t blob[STRONGHOLD_GAMEPAD_CONFIG_BLOB_BYTES]);
bool stronghold_gamepad_config_decode(
    const uint8_t *blob,
    size_t blob_size,
    StrongholdGamepadConfig *config);

#endif
