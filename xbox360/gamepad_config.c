#include "gamepad_config.h"

#include <limits.h>
#include <string.h>

#define CONFIG_VERSION 1u
#define CONFIG_BINDINGS_OFFSET 12u
#define CONFIG_CHECKSUM_OFFSET 28u

static const uint16_t physical_button_masks[STRONGHOLD_GAMEPAD_BINDING_COUNT] = {
    STRONGHOLD_PAD_A, STRONGHOLD_PAD_B, STRONGHOLD_PAD_X, STRONGHOLD_PAD_Y,
    STRONGHOLD_PAD_START, STRONGHOLD_PAD_BACK, STRONGHOLD_PAD_L3,
    STRONGHOLD_PAD_R3, STRONGHOLD_PAD_LB, STRONGHOLD_PAD_RB,
    STRONGHOLD_PAD_DPAD_UP, STRONGHOLD_PAD_DPAD_DOWN,
    STRONGHOLD_PAD_DPAD_LEFT, STRONGHOLD_PAD_DPAD_RIGHT
};

static uint32_t checksum_fnv1a(const uint8_t *data, size_t size)
{
    uint32_t hash = UINT32_C(2166136261);
    for (size_t i = 0u; i < size; ++i) {
        hash ^= data[i];
        hash *= UINT32_C(16777619);
    }
    return hash;
}

static void write_u32_le(uint8_t *destination, uint32_t value)
{
    destination[0] = (uint8_t)value;
    destination[1] = (uint8_t)(value >> 8);
    destination[2] = (uint8_t)(value >> 16);
    destination[3] = (uint8_t)(value >> 24);
}

static uint32_t read_u32_le(const uint8_t *source)
{
    return (uint32_t)source[0] |
        ((uint32_t)source[1] << 8) |
        ((uint32_t)source[2] << 16) |
        ((uint32_t)source[3] << 24);
}

static int16_t negate_axis(int16_t value)
{
    return value == INT16_MIN ? INT16_MAX : (int16_t)-value;
}

void stronghold_gamepad_config_defaults(StrongholdGamepadConfig *config)
{
    if (config == NULL)
        return;

    memset(config, 0, sizeof(*config));
    for (uint8_t i = 0u; i < STRONGHOLD_GAMEPAD_BINDING_COUNT; ++i)
        config->binding[i] = i;

    config->left_deadzone_percent = 8u;
    config->right_deadzone_percent = 12u;
    config->cursor_sensitivity_percent = 100u;
    config->camera_sensitivity_percent = 100u;
    config->precision_cursor_percent = 35u;
}

bool stronghold_gamepad_config_valid(const StrongholdGamepadConfig *config)
{
    if (config == NULL ||
        config->left_deadzone_percent < 3u ||
        config->left_deadzone_percent > 20u ||
        config->right_deadzone_percent < 3u ||
        config->right_deadzone_percent > 20u ||
        config->cursor_sensitivity_percent < 50u ||
        config->cursor_sensitivity_percent > 200u ||
        config->camera_sensitivity_percent < 50u ||
        config->camera_sensitivity_percent > 200u ||
        config->precision_cursor_percent < 15u ||
        config->precision_cursor_percent > 60u)
        return false;

    uint16_t seen = 0u;
    for (size_t i = 0u; i < STRONGHOLD_GAMEPAD_BINDING_COUNT; ++i) {
        const uint8_t physical = config->binding[i];
        if (physical >= STRONGHOLD_GAMEPAD_BINDING_COUNT)
            return false;
        const uint16_t bit = (uint16_t)(1u << physical);
        if ((seen & bit) != 0u)
            return false;
        seen |= bit;
    }
    return true;
}

bool stronghold_gamepad_config_rebind(
    StrongholdGamepadConfig *config,
    StrongholdGamepadBinding action,
    uint8_t physical_button_index)
{
    if (!stronghold_gamepad_config_valid(config) ||
        (unsigned)action >= STRONGHOLD_GAMEPAD_BINDING_COUNT ||
        physical_button_index >= STRONGHOLD_GAMEPAD_BINDING_COUNT)
        return false;

    const uint8_t old_physical = config->binding[action];
    if (old_physical == physical_button_index)
        return true;

    size_t other_action = STRONGHOLD_GAMEPAD_BINDING_COUNT;
    for (size_t i = 0u; i < STRONGHOLD_GAMEPAD_BINDING_COUNT; ++i) {
        if (config->binding[i] == physical_button_index) {
            other_action = i;
            break;
        }
    }
    if (other_action == STRONGHOLD_GAMEPAD_BINDING_COUNT)
        return false;

    config->binding[action] = physical_button_index;
    config->binding[other_action] = old_physical;
    return stronghold_gamepad_config_valid(config);
}

bool stronghold_gamepad_config_apply(
    const StrongholdGamepadConfig *config,
    const StrongholdGamepadSample *physical,
    StrongholdGamepadSample *logical)
{
    if (!stronghold_gamepad_config_valid(config) ||
        physical == NULL || logical == NULL)
        return false;

    const uint16_t physical_buttons = physical->buttons;
    *logical = *physical;
    logical->buttons = 0u;
    for (size_t action = 0u; action < STRONGHOLD_GAMEPAD_BINDING_COUNT; ++action) {
        const uint16_t source_mask =
            physical_button_masks[config->binding[action]];
        if ((physical_buttons & source_mask) != 0u)
            logical->buttons |= physical_button_masks[action];
    }

    if (config->invert_cursor_y)
        logical->left_y = negate_axis(logical->left_y);
    if (config->invert_camera_y)
        logical->right_y = negate_axis(logical->right_y);
    return true;
}

static int32_t scale_speed(int32_t base_speed_fp, uint8_t sensitivity)
{
    if (base_speed_fp <= 0)
        return 0;
    const int64_t scaled = (int64_t)base_speed_fp * sensitivity / 100;
    return scaled > INT32_MAX ? INT32_MAX : (int32_t)scaled;
}

int32_t stronghold_gamepad_config_cursor_speed(
    const StrongholdGamepadConfig *config, int32_t base_speed_fp)
{
    if (!stronghold_gamepad_config_valid(config))
        return base_speed_fp > 0 ? base_speed_fp : 0;
    return scale_speed(base_speed_fp, config->cursor_sensitivity_percent);
}

int32_t stronghold_gamepad_config_camera_speed(
    const StrongholdGamepadConfig *config, int32_t base_speed_fp)
{
    if (!stronghold_gamepad_config_valid(config))
        return base_speed_fp > 0 ? base_speed_fp : 0;
    return scale_speed(base_speed_fp, config->camera_sensitivity_percent);
}

bool stronghold_gamepad_config_encode(
    const StrongholdGamepadConfig *config,
    uint8_t blob[STRONGHOLD_GAMEPAD_CONFIG_BLOB_BYTES])
{
    if (!stronghold_gamepad_config_valid(config) || blob == NULL)
        return false;

    memset(blob, 0, STRONGHOLD_GAMEPAD_CONFIG_BLOB_BYTES);
    blob[0] = 'S';
    blob[1] = 'H';
    blob[2] = 'G';
    blob[3] = 'P';
    blob[4] = CONFIG_VERSION;
    blob[5] = STRONGHOLD_GAMEPAD_BINDING_COUNT;
    blob[6] = config->left_deadzone_percent;
    blob[7] = config->right_deadzone_percent;
    blob[8] = config->cursor_sensitivity_percent;
    blob[9] = config->camera_sensitivity_percent;
    blob[10] = config->precision_cursor_percent;
    blob[11] = (uint8_t)((config->invert_cursor_y ? 1u : 0u) |
        (config->invert_camera_y ? 2u : 0u));
    memcpy(blob + CONFIG_BINDINGS_OFFSET, config->binding,
        STRONGHOLD_GAMEPAD_BINDING_COUNT);
    write_u32_le(blob + CONFIG_CHECKSUM_OFFSET,
        checksum_fnv1a(blob, CONFIG_CHECKSUM_OFFSET));
    return true;
}

bool stronghold_gamepad_config_decode(
    const uint8_t *blob,
    size_t blob_size,
    StrongholdGamepadConfig *config)
{
    if (blob == NULL || config == NULL ||
        blob_size != STRONGHOLD_GAMEPAD_CONFIG_BLOB_BYTES ||
        blob[0] != 'S' || blob[1] != 'H' || blob[2] != 'G' || blob[3] != 'P' ||
        blob[4] != CONFIG_VERSION ||
        blob[5] != STRONGHOLD_GAMEPAD_BINDING_COUNT ||
        (blob[11] & 0xFCu) != 0u)
        return false;

    if (read_u32_le(blob + CONFIG_CHECKSUM_OFFSET) !=
        checksum_fnv1a(blob, CONFIG_CHECKSUM_OFFSET))
        return false;

    for (size_t i = CONFIG_BINDINGS_OFFSET +
         STRONGHOLD_GAMEPAD_BINDING_COUNT; i < CONFIG_CHECKSUM_OFFSET; ++i) {
        if (blob[i] != 0u)
            return false;
    }

    StrongholdGamepadConfig decoded = {0};
    decoded.left_deadzone_percent = blob[6];
    decoded.right_deadzone_percent = blob[7];
    decoded.cursor_sensitivity_percent = blob[8];
    decoded.camera_sensitivity_percent = blob[9];
    decoded.precision_cursor_percent = blob[10];
    decoded.invert_cursor_y = (blob[11] & 1u) != 0u;
    decoded.invert_camera_y = (blob[11] & 2u) != 0u;
    memcpy(decoded.binding, blob + CONFIG_BINDINGS_OFFSET,
        STRONGHOLD_GAMEPAD_BINDING_COUNT);
    if (!stronghold_gamepad_config_valid(&decoded))
        return false;
    *config = decoded;
    return true;
}
