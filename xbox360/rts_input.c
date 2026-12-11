#include "rts_input.h"

#include <limits.h>
#include <stddef.h>

#define FP_ONE 65536
#define GRID_UNITS 32
#define GRID_FP (GRID_UNITS * FP_ONE)

#define LEFT_DEADZONE_RAW 2621u  /* 8%: cursor stick */
#define RIGHT_DEADZONE_RAW 3932u /* 12%: camera stick */
#define AXIS_Q 1000

static uint32_t isqrt_u64(uint64_t value)
{
    uint64_t bit = (uint64_t)1u << 62;
    uint64_t result = 0u;
    while (bit > value) bit >>= 2;
    while (bit != 0u) {
        if (value >= result + bit) {
            value -= result + bit;
            result = (result >> 1) + bit;
        } else {
            result >>= 1;
        }
        bit >>= 2;
    }
    return result > UINT32_MAX ? UINT32_MAX : (uint32_t)result;
}

/* Match gamepad_state.c: radial deadzone, then a linear cursor or cubic
 * camera response. This avoids diagonal deadzone and sensitivity drift. */
static int32_t axis_component(
    int16_t raw_x, int16_t raw_y, bool x_axis,
    uint32_t deadzone, bool cubic)
{
    const int32_t x = raw_x;
    const int32_t y = raw_y;
    const uint64_t magnitude_squared =
        (uint64_t)((int64_t)x * x) + (uint64_t)((int64_t)y * y);
    const uint32_t magnitude = isqrt_u64(magnitude_squared);
    const int32_t component = x_axis ? x : y;
    if (magnitude <= deadzone || component == 0)
        return 0;

    uint32_t scaled =
        ((magnitude - deadzone) * AXIS_Q) / (32767u - deadzone);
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

static int32_t clamp_i64(int64_t v)
{
    if (v > INT32_MAX) return INT32_MAX;
    if (v < INT32_MIN) return INT32_MIN;
    return (int32_t)v;
}

static int32_t snap_grid(int32_t value_fp)
{
    const int64_t half = GRID_FP / 2;
    int64_t v = value_fp;
    if (v >= 0) return clamp_i64(((v + half) / GRID_FP) * GRID_FP);
    return clamp_i64(-(((-v + half) / GRID_FP) * GRID_FP));
}

void stronghold_rts_input_init(StrongholdRtsInputState *s,
                               int32_t cx, int32_t cy,
                               int32_t fx, int32_t fy)
{
    if (!s) return;
    *s = (StrongholdRtsInputState){0};
    s->mode = STRONGHOLD_RTS_IDLE;
    s->category = STRONGHOLD_RTS_DEFENCE;
    s->camera_x_fp = cx; s->camera_y_fp = cy;
    s->focus_x_fp = snap_grid(fx); s->focus_y_fp = snap_grid(fy);
}

void stronghold_rts_input_update(StrongholdRtsInputState *s,
                                 const StrongholdRtsPadSample *p,
                                 uint32_t dt_ms, int32_t camera_speed,
                                 int32_t focus_speed,
                                 StrongholdRtsInputOutput *o)
{
    if (!o) return;
    *o = (StrongholdRtsInputOutput){0};
    if (!s || !p) return;
    if (dt_ms > 100u) dt_ms = 100u; /* deterministic hitch clamp */
    const uint32_t held = p->buttons |
        (p->left_trigger >= 30u ? (1u << 15) : 0u) |
        (p->right_trigger >= 30u ? (1u << 16) : 0u);
    o->pressed = held & ~s->previous_buttons;
    s->previous_buttons = held;

    if (o->pressed & STRONGHOLD_RTS_BUTTON_Y) {
        s->mode = s->mode == STRONGHOLD_RTS_BUILD
            ? STRONGHOLD_RTS_COMMAND : STRONGHOLD_RTS_BUILD;
        o->actions |= STRONGHOLD_RTS_ACT_MODE_CHANGED;
    }
    if (o->pressed & STRONGHOLD_RTS_BUTTON_B) {
        s->mode = STRONGHOLD_RTS_IDLE;
        o->actions |= STRONGHOLD_RTS_ACT_CANCEL;
    }
    if (o->pressed & STRONGHOLD_RTS_BUTTON_UP) s->category = STRONGHOLD_RTS_DEFENCE;
    if (o->pressed & STRONGHOLD_RTS_BUTTON_DOWN) s->category = STRONGHOLD_RTS_FOOD;
    if (o->pressed & STRONGHOLD_RTS_BUTTON_LEFT) s->category = STRONGHOLD_RTS_TROOPS;
    if (o->pressed & STRONGHOLD_RTS_BUTTON_RIGHT) s->category = STRONGHOLD_RTS_SUPPORT;
    if (o->pressed & (STRONGHOLD_RTS_BUTTON_UP | STRONGHOLD_RTS_BUTTON_DOWN |
                      STRONGHOLD_RTS_BUTTON_LEFT | STRONGHOLD_RTS_BUTTON_RIGHT))
        o->actions |= STRONGHOLD_RTS_ACT_CATEGORY_CHANGED;

    if (o->pressed & STRONGHOLD_RTS_BUTTON_LB) {
        s->selected_group = (uint8_t)((s->selected_group + 1u) & 3u);
        o->actions |= STRONGHOLD_RTS_ACT_GROUP_CHANGED;
    }
    if (o->pressed & STRONGHOLD_RTS_BUTTON_RB) {
        s->selected_group = (uint8_t)((s->selected_group + 3u) & 3u);
        o->actions |= STRONGHOLD_RTS_ACT_GROUP_CHANGED;
    }
    if (o->pressed & STRONGHOLD_RTS_BUTTON_A) {
        o->actions |= STRONGHOLD_RTS_ACT_CONFIRM;
        o->confirm_order_mode = s->order_mode;
    }
    if ((o->pressed & STRONGHOLD_RTS_BUTTON_X) != 0u &&
        s->mode == STRONGHOLD_RTS_BUILD) {
        o->actions |= STRONGHOLD_RTS_ACT_AUTO_TEMPLATE;
        switch (s->category) {
        case STRONGHOLD_RTS_FOOD:
            o->auto_template = STRONGHOLD_RTS_TEMPLATE_FARM;
            break;
        case STRONGHOLD_RTS_TROOPS:
            o->auto_template = STRONGHOLD_RTS_TEMPLATE_BARRACKS;
            break;
        case STRONGHOLD_RTS_SUPPORT:
            o->auto_template = STRONGHOLD_RTS_TEMPLATE_WORKSHOP;
            break;
        case STRONGHOLD_RTS_DEFENCE:
        default:
            o->auto_template = STRONGHOLD_RTS_TEMPLATE_TOWER;
            break;
        }
    }
    o->confirm_order_mode = s->order_mode;
    if (o->pressed & STRONGHOLD_RTS_BUTTON_BACK) o->actions |= STRONGHOLD_RTS_ACT_PAUSE_MENU;
    if (o->pressed & STRONGHOLD_RTS_BUTTON_START) o->actions |= STRONGHOLD_RTS_ACT_QUICK_SETTINGS;
    if (o->pressed & (1u << 15)) {
        s->order_mode = STRONGHOLD_RTS_ORDER_PATROL_HOLD;
        o->actions |= STRONGHOLD_RTS_ACT_ORDER_CHANGED;
    }
    if (o->pressed & (1u << 16)) {
        s->order_mode = STRONGHOLD_RTS_ORDER_ATTACK_CHASE;
        o->actions |= STRONGHOLD_RTS_ACT_ORDER_CHANGED;
    }

    /* Canonical Xbox 360 RTS contract:
     * left stick = virtual cursor / focus; right stick = camera.
     * Keep this mapping identical to gamepad_state.c. */
    const int32_t lx = axis_component(
        p->left_x, p->left_y, true, LEFT_DEADZONE_RAW, false);
    const int32_t ly = axis_component(
        p->left_x, p->left_y, false, LEFT_DEADZONE_RAW, false);
    const int32_t rx = axis_component(
        p->right_x, p->right_y, true, RIGHT_DEADZONE_RAW, true);
    const int32_t ry = axis_component(
        p->right_x, p->right_y, false, RIGHT_DEADZONE_RAW, true);
    const int32_t boost = (held & (STRONGHOLD_RTS_BUTTON_LB |
                                   STRONGHOLD_RTS_BUTTON_RB)) ? 1300 : 1000;
    const int64_t camera_scale = (int64_t)camera_speed * dt_ms * boost / 1000000000;
    const int64_t focus_scale = (int64_t)focus_speed * dt_ms / 1000000;

    /* Final SH360 layout: LS pans the camera in every RTS mode. */
    o->camera_dx_fp = clamp_i64((int64_t)lx * camera_scale);
    o->camera_dy_fp = clamp_i64(-(int64_t)ly * camera_scale);
    s->camera_x_fp = clamp_i64((int64_t)s->camera_x_fp + o->camera_dx_fp);
    s->camera_y_fp = clamp_i64((int64_t)s->camera_y_fp + o->camera_dy_fp);

    /* RS owns the virtual placement cursor while a contextual mode is active. */
    if (s->mode != STRONGHOLD_RTS_IDLE) {
        o->focus_dx_fp = clamp_i64((int64_t)rx * focus_scale);
        o->focus_dy_fp = clamp_i64((int64_t)ry * focus_scale);
        s->focus_x_fp = snap_grid(clamp_i64((int64_t)s->focus_x_fp + o->focus_dx_fp));
        s->focus_y_fp = snap_grid(clamp_i64((int64_t)s->focus_y_fp + o->focus_dy_fp));
        o->focus_active = true;
    }
    o->focus_grid_x = s->focus_x_fp / GRID_FP;
    o->focus_grid_y = s->focus_y_fp / GRID_FP;
}
