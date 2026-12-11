#include "gamepad_state.h"
#include <limits.h>
#include <stddef.h>
#define LEFT_DEADZONE_RAW 2621u
#define RIGHT_DEADZONE_RAW 3932u
#define AXIS_Q 1000
static uint32_t isqrt_u64(uint64_t value)
{
    uint64_t bit = (uint64_t)1u << 62, result = 0u;
    while (bit > value) bit >>= 2;
    while (bit != 0u) {
        if (value >= result + bit) {
            value -= result + bit;
            result = (result >> 1) + bit;
        } else result >>= 1;
        bit >>= 2;
    }
    return result > UINT32_MAX ? UINT32_MAX : (uint32_t)result;
}
static int32_t clamp_fp(int64_t value, int32_t maximum)
{
    if (value < 0) return 0;
    if (value > maximum) return maximum;
    return (int32_t)value;
}
static int32_t shape_component(int16_t raw_x, int16_t raw_y,
    bool x_axis, uint32_t deadzone, bool cubic)
{
    const int32_t x = raw_x, y = raw_y;
    const uint64_t mag2 = (uint64_t)((int64_t)x * x) + (uint64_t)((int64_t)y * y);
    const uint32_t magnitude = isqrt_u64(mag2);
    const int32_t component = x_axis ? x : y;
    if (magnitude <= deadzone || component == 0) return 0;
    uint32_t scaled = ((magnitude - deadzone) * AXIS_Q) / (32767u - deadzone);
    if (scaled > AXIS_Q) scaled = AXIS_Q;
    uint32_t response = scaled;
    if (cubic) {
        const uint64_t cube = (uint64_t)scaled * scaled * scaled;
        const uint32_t cubic_value = (uint32_t)(cube / 1000000u);
        response = (35u * scaled + 65u * cubic_value) / 100u;
    }
    int64_t shaped = ((int64_t)component * response) / magnitude;
    if (shaped > AXIS_Q) shaped = AXIS_Q;
    if (shaped < -AXIS_Q) shaped = -AXIS_Q;
    return (int32_t)shaped;
}
/* Mouse-style edge scrolling. The outer 1/16 of the viewport is a soft
 * acceleration band: camera motion starts gently and reaches full configured
 * speed at the physical edge. */
static uint32_t edge_scroll_strength(int32_t cursor_fp, uint32_t extent,
    bool toward_low)
{
    if (extent < 2u) return 0u;
    const uint32_t maximum = extent - 1u;
    uint32_t band = extent / 16u;
    if (band < 4u) band = 4u;
    if (band > maximum / 2u) band = maximum / 2u;
    if (band == 0u) return 0u;

    uint32_t position = (uint32_t)(cursor_fp >> 16);
    if (position > maximum) position = maximum;

    if (toward_low) {
        if (position >= band) return 0u;
        return ((band - position) * AXIS_Q) / band;
    }

    const uint32_t distance = maximum - position;
    if (distance >= band) return 0u;
    return ((band - distance) * AXIS_Q) / band;
}

static void update_buffer(StrongholdGamepadState *state, uint32_t rising)
{
    for (unsigned i = 0u; i < STRONGHOLD_PAD_BUTTON_COUNT; ++i) {
        const uint32_t bit = (uint32_t)1u << i;
        if ((state->buffered_pressed & bit) != 0u) {
            if (state->buffered_age[i] == 0u) state->buffered_pressed &= ~bit;
            else --state->buffered_age[i];
        }
        if ((rising & bit) != 0u) {
            state->buffered_pressed |= bit;
            state->buffered_age[i] = 1u;
        }
    }
}
void stronghold_gamepad_update(StrongholdGamepadState *state,
    const StrongholdGamepadSample *sample, uint32_t viewport_width,
    uint32_t viewport_height, int32_t cursor_speed_fp, int32_t camera_speed_fp,
    int32_t camera_max_x_fp, int32_t camera_max_y_fp)
{
    stronghold_gamepad_update_masked(state, sample, viewport_width, viewport_height,
        cursor_speed_fp, camera_speed_fp, camera_max_x_fp, camera_max_y_fp, false);
}
void stronghold_gamepad_update_masked(StrongholdGamepadState *state,
    const StrongholdGamepadSample *sample, uint32_t viewport_width,
    uint32_t viewport_height, int32_t cursor_speed_fp, int32_t camera_speed_fp,
    int32_t camera_max_x_fp, int32_t camera_max_y_fp, bool consume_right_y_for_zoom)
{
    if (state == NULL || sample == NULL || viewport_width == 0u || viewport_height == 0u)
        return;
    if (cursor_speed_fp < 0) cursor_speed_fp = 0;
    if (camera_speed_fp < 0) camera_speed_fp = 0;
    if (camera_max_x_fp < 0) camera_max_x_fp = 0;
    if (camera_max_y_fp < 0) camera_max_y_fp = 0;
    uint32_t held = sample->buttons;
    if (sample->left_trigger >= 30u) held |= STRONGHOLD_PAD_LT;
    if (sample->right_trigger >= 30u) held |= STRONGHOLD_PAD_RT;
    const uint32_t rising = held & ~state->held;
    state->pressed = rising;
    state->released = state->held & ~held;
    state->held = held;
    ++state->frame_number;
    update_buffer(state, rising);
    /* Final SH360 layout: RS owns the virtual cursor; LS pans the camera.
     * Cursor rate is 240 px/s through the 35% precision band, then ramps to
     * 1800 px/s at full deflection. LB multiplies cursor velocity by 3 while
     * held; its tap action is handled separately by pad_commands.c. */
    const int32_t lx = shape_component(sample->left_x, sample->left_y, true, LEFT_DEADZONE_RAW, false);
    const int32_t ly = -shape_component(sample->left_x, sample->left_y, false, LEFT_DEADZONE_RAW, false);
    const int32_t rx_raw = sample->right_x;
    const int32_t ry_raw = sample->right_y;
    (void)consume_right_y_for_zoom; /* RS-Y is pointer motion in the final layout. */
    const uint64_t right_mag2 =
        (uint64_t)((int64_t)rx_raw * rx_raw) +
        (uint64_t)((int64_t)ry_raw * ry_raw);
    const uint32_t right_magnitude = isqrt_u64(right_mag2);
    const uint32_t cursor_deadzone = RIGHT_DEADZONE_RAW;
    const uint32_t precision_limit = (32767u * 35u) / 100u;
    int32_t cursor_velocity_fp = 0;
    if (right_magnitude > cursor_deadzone) {
        const int32_t fine_velocity_fp = (int32_t)(((int64_t)PAD_V_FINE * 65536) / 60);
        const int32_t configured_fast_fp = cursor_speed_fp;
        const int32_t fast_limit_fp = (int32_t)(((int64_t)PAD_V_FAST * 65536) / 60);
        const int32_t fast_velocity_fp =
            configured_fast_fp > 0 && configured_fast_fp < fast_limit_fp
                ? configured_fast_fp : fast_limit_fp;
        if (right_magnitude <= precision_limit) {
            cursor_velocity_fp = (int32_t)(
                ((int64_t)fine_velocity_fp *
                 (right_magnitude - cursor_deadzone)) /
                (precision_limit - cursor_deadzone));
        } else {
            cursor_velocity_fp = fine_velocity_fp + (int32_t)(
                ((int64_t)(fast_velocity_fp - fine_velocity_fp) *
                 (right_magnitude - precision_limit)) /
                (32767u - precision_limit));
        }
        if ((state->held & STRONGHOLD_PAD_LB) != 0u)
            cursor_velocity_fp *= PAD_SNAP_MULT; /* PRO fast-hold multiplier */
    }
    const int32_t cursor_direction_x = right_magnitude > cursor_deadzone
        ? (int32_t)(((int64_t)rx_raw * AXIS_Q) / right_magnitude) : 0;
    const int32_t cursor_direction_y = right_magnitude > cursor_deadzone
        ? -(int32_t)(((int64_t)ry_raw * AXIS_Q) / right_magnitude) : 0;

    const uint32_t max_view_x = viewport_width - 1u, max_view_y = viewport_height - 1u;
    const int32_t cursor_max_x = max_view_x > (uint32_t)(INT32_MAX >> 16)
        ? INT32_MAX : (int32_t)(max_view_x << 16);
    const int32_t cursor_max_y = max_view_y > (uint32_t)(INT32_MAX >> 16)
        ? INT32_MAX : (int32_t)(max_view_y << 16);
    /* RS moves the virtual pointer; continuing outward at a screen edge
     * scrolls the map. This retains familiar Stronghold PC edge-scroll. */
    state->cursor_x_fp = clamp_fp((int64_t)state->cursor_x_fp +
        ((int64_t)cursor_direction_x * cursor_velocity_fp) / AXIS_Q, cursor_max_x);
    state->cursor_y_fp = clamp_fp((int64_t)state->cursor_y_fp +
        ((int64_t)cursor_direction_y * cursor_velocity_fp) / AXIS_Q, cursor_max_y);

    const uint32_t edge_left = cursor_direction_x < 0
        ? edge_scroll_strength(state->cursor_x_fp, viewport_width, true) : 0u;
    const uint32_t edge_right = cursor_direction_x > 0
        ? edge_scroll_strength(state->cursor_x_fp, viewport_width, false) : 0u;
    const uint32_t edge_top = cursor_direction_y < 0
        ? edge_scroll_strength(state->cursor_y_fp, viewport_height, true) : 0u;
    const uint32_t edge_bottom = cursor_direction_y > 0
        ? edge_scroll_strength(state->cursor_y_fp, viewport_height, false) : 0u;

    const int64_t edge_dx = (int64_t)camera_speed_fp *
        ((int64_t)edge_right * (cursor_direction_x > 0 ? cursor_direction_x : 0) -
         (int64_t)edge_left * (cursor_direction_x < 0 ? -cursor_direction_x : 0)) /
        ((int64_t)AXIS_Q * AXIS_Q);
    const int64_t edge_dy = (int64_t)camera_speed_fp *
        ((int64_t)edge_bottom * (cursor_direction_y > 0 ? cursor_direction_y : 0) -
         (int64_t)edge_top * (cursor_direction_y < 0 ? -cursor_direction_y : 0)) /
        ((int64_t)AXIS_Q * AXIS_Q);

    state->camera_x_fp = clamp_fp((int64_t)state->camera_x_fp +
        ((int64_t)lx * camera_speed_fp) / AXIS_Q + edge_dx,
        camera_max_x_fp);
    state->camera_y_fp = clamp_fp((int64_t)state->camera_y_fp -
        ((int64_t)ly * camera_speed_fp) / AXIS_Q + edge_dy,
        camera_max_y_fp);
}
uint32_t stronghold_gamepad_take_pressed(StrongholdGamepadState *state, uint32_t button_mask)
{
    if (state == NULL) return 0u;
    const uint32_t result = state->buffered_pressed & button_mask;
    state->buffered_pressed &= ~result;
    return result;
}
