#include "gamepad_state.h"
#include <limits.h>
#include <stddef.h>
#define LEFT_DEADZONE_RAW 2621u
#define RIGHT_DEADZONE_RAW 3932u
#define AXIS_Q 1000
/* A 2-axis signed-16-bit stick has a maximum squared magnitude of 2^31. */
static uint32_t isqrt_u32(uint32_t value)
{
    uint32_t bit = UINT32_C(1) << 30;
    uint32_t result = 0u;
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
static int32_t clamp_fp(int64_t value, int32_t maximum)
{
    if (value < 0) return 0;
    if (value > maximum) return maximum;
    return (int32_t)value;
}
static uint32_t stick_magnitude(int16_t raw_x, int16_t raw_y)
{
    const int32_t x = raw_x;
    const int32_t y = raw_y;
    const uint32_t magnitude_squared = (uint32_t)(
        (uint64_t)((int64_t)x * x) + (uint64_t)((int64_t)y * y));
    return isqrt_u32(magnitude_squared);
}

static int32_t shape_component(int16_t component, uint32_t magnitude,
    uint32_t deadzone, bool cubic)
{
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
    /* Each radial magnitude is shared by the X and Y response curves. */
    const uint32_t left_magnitude = stick_magnitude(sample->left_x, sample->left_y);
    const uint32_t right_magnitude = stick_magnitude(sample->right_x, sample->right_y);
    const int32_t lx = shape_component(
        sample->left_x, left_magnitude, LEFT_DEADZONE_RAW, false);
    /* XInput thumb-Y is positive when pushed up; screen-space Y grows down. */
    const int32_t ly = -shape_component(
        sample->left_y, left_magnitude, LEFT_DEADZONE_RAW, false);
    const int32_t rx = shape_component(
        sample->right_x, right_magnitude, RIGHT_DEADZONE_RAW, true);
    const int32_t ry = consume_right_y_for_zoom ? 0 :
        shape_component(sample->right_y, right_magnitude, RIGHT_DEADZONE_RAW, true);
    const uint32_t max_view_x = viewport_width - 1u, max_view_y = viewport_height - 1u;
    const int32_t cursor_max_x = max_view_x > (uint32_t)(INT32_MAX >> 16)
        ? INT32_MAX : (int32_t)(max_view_x << 16);
    const int32_t cursor_max_y = max_view_y > (uint32_t)(INT32_MAX >> 16)
        ? INT32_MAX : (int32_t)(max_view_y << 16);
    /* Move the virtual mouse first. When it reaches an edge and the same
     * stick continues outward, scroll the world underneath the pointer. */
    state->cursor_x_fp = clamp_fp((int64_t)state->cursor_x_fp +
        ((int64_t)lx * cursor_speed_fp) / AXIS_Q, cursor_max_x);
    state->cursor_y_fp = clamp_fp((int64_t)state->cursor_y_fp +
        ((int64_t)ly * cursor_speed_fp) / AXIS_Q, cursor_max_y);

    const uint32_t edge_left = lx < 0
        ? edge_scroll_strength(state->cursor_x_fp, viewport_width, true) : 0u;
    const uint32_t edge_right = lx > 0
        ? edge_scroll_strength(state->cursor_x_fp, viewport_width, false) : 0u;
    const uint32_t edge_top = ly < 0
        ? edge_scroll_strength(state->cursor_y_fp, viewport_height, true) : 0u;
    const uint32_t edge_bottom = ly > 0
        ? edge_scroll_strength(state->cursor_y_fp, viewport_height, false) : 0u;

    const int64_t edge_dx = (int64_t)camera_speed_fp *
        ((int64_t)edge_right * (lx > 0 ? lx : 0) -
         (int64_t)edge_left * (lx < 0 ? -lx : 0)) /
        ((int64_t)AXIS_Q * AXIS_Q);
    const int64_t edge_dy = (int64_t)camera_speed_fp *
        ((int64_t)edge_bottom * (ly > 0 ? ly : 0) -
         (int64_t)edge_top * (ly < 0 ? -ly : 0)) /
        ((int64_t)AXIS_Q * AXIS_Q);

    state->camera_x_fp = clamp_fp((int64_t)state->camera_x_fp +
        ((int64_t)rx * camera_speed_fp) / AXIS_Q + edge_dx,
        camera_max_x_fp);
    state->camera_y_fp = clamp_fp((int64_t)state->camera_y_fp -
        ((int64_t)ry * camera_speed_fp) / AXIS_Q + edge_dy,
        camera_max_y_fp);
}
uint32_t stronghold_gamepad_take_pressed(StrongholdGamepadState *state, uint32_t button_mask)
{
    if (state == NULL) return 0u;
    const uint32_t result = state->buffered_pressed & button_mask;
    state->buffered_pressed &= ~result;
    return result;
}
