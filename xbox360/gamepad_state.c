#include "gamepad_state.h"

#include <limits.h>
#include <stddef.h>

#define Q1000_ONE 1000
#define LEFT_DEAD_ZONE_Q1000 120
#define RIGHT_DEAD_ZONE_Q1000 80
#define LT_THRESHOLD 30u

typedef struct {
    int32_t x;
    int32_t y;
} Axis2Q1000;

static uint32_t isqrt_u32(uint32_t value)
{
    uint32_t result = 0u;
    uint32_t bit = 1u << 30;
    while (bit > value)
        bit >>= 2;
    while (bit != 0u) {
        if (value >= result + bit) {
            value -= result + bit;
            result = (result >> 1) + bit;
        } else {
            result >>= 1;
        }
        bit >>= 2;
    }
    return result;
}

static int32_t raw_axis_q1000(int16_t raw)
{
    if (raw < 0)
        return ((int32_t)raw * Q1000_ONE) / 32768;
    return ((int32_t)raw * Q1000_ONE) / 32767;
}

static Axis2Q1000 shape_radial(
    int16_t raw_x,
    int16_t raw_y,
    int32_t dead_zone,
    bool cubic)
{
    int32_t x = raw_axis_q1000(raw_x);
    int32_t y = raw_axis_q1000(raw_y);
    uint32_t magnitude = isqrt_u32((uint32_t)(x * x + y * y));

    if (magnitude <= (uint32_t)dead_zone)
        return (Axis2Q1000){0, 0};

    /* Clamp diagonal gate values to the physical unit circle. */
    if (magnitude > Q1000_ONE) {
        x = (x * Q1000_ONE) / (int32_t)magnitude;
        y = (y * Q1000_ONE) / (int32_t)magnitude;
        magnitude = Q1000_ONE;
    }

    int32_t scaled =
        (((int32_t)magnitude - dead_zone) * Q1000_ONE) /
        (Q1000_ONE - dead_zone);
    if (scaled > Q1000_ONE)
        scaled = Q1000_ONE;

    const int32_t response = cubic
        ? (scaled * scaled * scaled) / 1000000
        : scaled;
    return (Axis2Q1000){
        (x * response) / (int32_t)magnitude,
        (y * response) / (int32_t)magnitude
    };
}

static int32_t clamp_fp(int64_t value, int32_t maximum)
{
    if (value < 0)
        return 0;
    if (value > maximum)
        return maximum;
    return (int32_t)value;
}

static int32_t viewport_max_fp(uint32_t extent)
{
    if (extent == 0u)
        return 0;
    if (extent - 1u > (uint32_t)(INT32_MAX >> 16))
        return INT32_MAX;
    return (int32_t)((extent - 1u) << 16);
}

void stronghold_gamepad_set_mode(
    StrongholdGamepadState *state,
    StrongholdControlMode mode)
{
    if (state == NULL)
        return;
    if (mode < STRONGHOLD_CONTROL_IDLE || mode > STRONGHOLD_CONTROL_MENU)
        mode = STRONGHOLD_CONTROL_IDLE;
    state->mode = mode;
}

void stronghold_gamepad_update(
    StrongholdGamepadState *state,
    const StrongholdGamepadSample *sample,
    uint32_t viewport_width,
    uint32_t viewport_height,
    int32_t focus_speed_fp,
    int32_t camera_speed_fp,
    int32_t camera_max_x_fp,
    int32_t camera_max_y_fp)
{
    if (state == NULL || sample == NULL ||
        viewport_width == 0u || viewport_height == 0u)
        return;

    if (focus_speed_fp < 0)
        focus_speed_fp = 0;
    if (camera_speed_fp < 0)
        camera_speed_fp = 0;
    if (camera_max_x_fp < 0)
        camera_max_x_fp = 0;
    if (camera_max_y_fp < 0)
        camera_max_y_fp = 0;

    uint32_t held = sample->buttons;
    if (sample->left_trigger >= LT_THRESHOLD)
        held |= STRONGHOLD_PAD_LT;
    if (sample->right_trigger >= LT_THRESHOLD)
        held |= STRONGHOLD_PAD_RT;

    state->pressed = held & ~state->held;
    state->released = state->held & ~held;
    state->held = held;

    const Axis2Q1000 left = shape_radial(
        sample->left_x, sample->left_y, LEFT_DEAD_ZONE_Q1000, true);
    const Axis2Q1000 right = shape_radial(
        sample->right_x, sample->right_y, RIGHT_DEAD_ZONE_Q1000, false);
    const bool lt_down = (held & STRONGHOLD_PAD_LT) != 0u;
    const bool gameplay_active = state->mode != STRONGHOLD_CONTROL_MENU;
    const bool camera_boost_allowed =
        state->mode != STRONGHOLD_CONTROL_SQUAD &&
        state->mode != STRONGHOLD_CONTROL_MENU;
    const bool boost = camera_boost_allowed &&
        (held & (STRONGHOLD_PAD_LB | STRONGHOLD_PAD_RB)) != 0u;
    const int32_t boost_q1000 = boost ? 1300 : 1000;
    const int32_t camera_x = gameplay_active ? left.x : 0;
    const int32_t camera_y = gameplay_active && !lt_down ? -left.y : 0;
    const int32_t focus_x = gameplay_active ? right.x : 0;
    const int32_t focus_y = gameplay_active ? -right.y : 0;

    state->camera_axis_x_q1000 = (int16_t)camera_x;
    state->camera_axis_y_q1000 = (int16_t)camera_y;
    state->focus_axis_x_q1000 = (int16_t)focus_x;
    state->focus_axis_y_q1000 = (int16_t)focus_y;
    state->zoom_axis_y_q1000 = gameplay_active && lt_down ? (int16_t)left.y : 0;

    state->camera_x_fp = clamp_fp(
        (int64_t)state->camera_x_fp +
            ((int64_t)camera_x * camera_speed_fp * boost_q1000) / 1000000,
        camera_max_x_fp);
    state->camera_y_fp = clamp_fp(
        (int64_t)state->camera_y_fp +
            ((int64_t)camera_y * camera_speed_fp * boost_q1000) / 1000000,
        camera_max_y_fp);

    state->cursor_x_fp = clamp_fp(
        (int64_t)state->cursor_x_fp +
            ((int64_t)focus_x * focus_speed_fp) / Q1000_ONE,
        viewport_max_fp(viewport_width));
    state->cursor_y_fp = clamp_fp(
        (int64_t)state->cursor_y_fp +
            ((int64_t)focus_y * focus_speed_fp) / Q1000_ONE,
        viewport_max_fp(viewport_height));
}
