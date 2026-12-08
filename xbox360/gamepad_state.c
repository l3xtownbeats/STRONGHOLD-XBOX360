#include "gamepad_state.h"
#include <limits.h>
#include <stddef.h>
#define LEFT_DEADZONE_RAW 3932u
#define RIGHT_DEADZONE_RAW 2621u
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
    int32_t camera_max_x_fp, int32_t camera_max_y_fp, bool consume_left_y_for_zoom)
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
    const int32_t lx = shape_component(sample->left_x, sample->left_y, true, LEFT_DEADZONE_RAW, true);
    const int32_t ly = consume_left_y_for_zoom ? 0 :
        shape_component(sample->left_x, sample->left_y, false, LEFT_DEADZONE_RAW, true);
    /* Hybrid linear/cubic response: predictable travel at full tilt, finer
       low-amplitude control around targets than a purely linear pointer. */
    const int32_t rx = shape_component(sample->right_x, sample->right_y, true, RIGHT_DEADZONE_RAW, true);
    const int32_t ry = shape_component(sample->right_x, sample->right_y, false, RIGHT_DEADZONE_RAW, true);
    const uint32_t max_view_x = viewport_width - 1u, max_view_y = viewport_height - 1u;
    const int32_t cursor_max_x = max_view_x > (uint32_t)(INT32_MAX >> 16)
        ? INT32_MAX : (int32_t)(max_view_x << 16);
    const int32_t cursor_max_y = max_view_y > (uint32_t)(INT32_MAX >> 16)
        ? INT32_MAX : (int32_t)(max_view_y << 16);
    state->camera_x_fp = clamp_fp((int64_t)state->camera_x_fp +
        ((int64_t)lx * camera_speed_fp) / AXIS_Q, camera_max_x_fp);
    state->camera_y_fp = clamp_fp((int64_t)state->camera_y_fp -
        ((int64_t)ly * camera_speed_fp) / AXIS_Q, camera_max_y_fp);
    state->cursor_x_fp = clamp_fp((int64_t)state->cursor_x_fp +
        ((int64_t)rx * cursor_speed_fp) / AXIS_Q, cursor_max_x);
    state->cursor_y_fp = clamp_fp((int64_t)state->cursor_y_fp +
        ((int64_t)ry * cursor_speed_fp) / AXIS_Q, cursor_max_y);
}

void stronghold_gamepad_update_layout(StrongholdGamepadState *state,
    const StrongholdGamepadSample *sample, uint32_t viewport_width,
    uint32_t viewport_height, int32_t cursor_speed_fp, int32_t camera_speed_fp,
    int32_t camera_max_x_fp, int32_t camera_max_y_fp,
    StrongholdPadLayout layout, bool consume_camera_y_for_zoom)
{
    if (sample == NULL) return;
    if (layout == STRONGHOLD_PAD_LAYOUT_CLASSIC) {
        stronghold_gamepad_update_masked(state, sample, viewport_width, viewport_height,
            cursor_speed_fp, camera_speed_fp, camera_max_x_fp, camera_max_y_fp,
            consume_camera_y_for_zoom);
        return;
    }
    if (layout != STRONGHOLD_PAD_LAYOUT_HALO_WARS) return;
    /* Swap stick roles without changing button/trigger state. Fine zoom owns
       the camera's vertical axis (RS-Y in this layout), never pointer LS-Y. */
    StrongholdGamepadSample mapped = *sample;
    mapped.left_x = sample->right_x;
    mapped.left_y = consume_camera_y_for_zoom ? 0 : sample->right_y;
    mapped.right_x = sample->left_x;
    mapped.right_y = sample->left_y;
    stronghold_gamepad_update(state, &mapped, viewport_width, viewport_height,
        cursor_speed_fp, camera_speed_fp, camera_max_x_fp, camera_max_y_fp);
}
uint32_t stronghold_gamepad_take_pressed(StrongholdGamepadState *state, uint32_t button_mask)
{
    if (state == NULL) return 0u;
    const uint32_t result = state->buffered_pressed & button_mask;
    state->buffered_pressed &= ~result;
    return result;
}
