#include "gamepad_state.h"

#include <limits.h>
#include <stddef.h>

static int32_t shape_axis(int16_t raw)
{
    const int32_t dead_zone = 7849;
    int32_t value = raw;
    const int32_t sign = value < 0 ? -1 : 1;
    if (value < 0)
        value = -value;
    if (value <= dead_zone)
        return 0;

    const int32_t scaled =
        ((value - dead_zone) * 1000) / (32767 - dead_zone);
    const int32_t squared = (scaled * scaled) / 1000;
    const int32_t cubed = (squared * scaled) / 1000;
    return sign * ((35 * scaled + 65 * cubed) / 100);
}

static int32_t clamp_fp(int64_t value, int32_t maximum)
{
    if (value < 0)
        return 0;
    if (value > maximum)
        return maximum;
    return (int32_t)value;
}

void stronghold_gamepad_update(
    StrongholdGamepadState *state,
    const StrongholdGamepadSample *sample,
    uint32_t viewport_width,
    uint32_t viewport_height,
    int32_t cursor_speed_fp,
    int32_t camera_speed_fp,
    int32_t camera_max_x_fp,
    int32_t camera_max_y_fp)
{
    if (state == NULL || sample == NULL ||
        viewport_width == 0u || viewport_height == 0u)
        return;

    if (cursor_speed_fp < 0)
        cursor_speed_fp = 0;
    if (camera_speed_fp < 0)
        camera_speed_fp = 0;
    if (camera_max_x_fp < 0)
        camera_max_x_fp = 0;
    if (camera_max_y_fp < 0)
        camera_max_y_fp = 0;

    uint32_t held = sample->buttons;
    if (sample->left_trigger >= 30u)
        held |= STRONGHOLD_PAD_LT;
    if (sample->right_trigger >= 30u)
        held |= STRONGHOLD_PAD_RT;

    state->pressed = held & ~state->held;
    state->released = state->held & ~held;
    state->held = held;

    const int32_t lx = shape_axis(sample->left_x);
    const int32_t ly = shape_axis(sample->left_y);
    const int32_t rx = shape_axis(sample->right_x);
    const int32_t ry = shape_axis(sample->right_y);

    const int32_t cursor_max_x =
        viewport_width - 1u > (uint32_t)(INT32_MAX >> 16)
            ? INT32_MAX : (int32_t)((viewport_width - 1u) << 16);
    const int32_t cursor_max_y =
        viewport_height - 1u > (uint32_t)(INT32_MAX >> 16)
            ? INT32_MAX : (int32_t)((viewport_height - 1u) << 16);

    state->cursor_x_fp = clamp_fp(
        (int64_t)state->cursor_x_fp +
            ((int64_t)lx * cursor_speed_fp) / 1000,
        cursor_max_x);
    state->cursor_y_fp = clamp_fp(
        (int64_t)state->cursor_y_fp +
            ((int64_t)ly * cursor_speed_fp) / 1000,
        cursor_max_y);
    state->camera_x_fp = clamp_fp(
        (int64_t)state->camera_x_fp +
            ((int64_t)rx * camera_speed_fp) / 1000,
        camera_max_x_fp);
    state->camera_y_fp = clamp_fp(
        (int64_t)state->camera_y_fp +
            ((int64_t)ry * camera_speed_fp) / 1000,
        camera_max_y_fp);
}
