#include "rts_input.h"

#include <limits.h>
#include <stddef.h>

#define FP_ONE 65536
#define GRID_UNITS 32
#define GRID_FP (GRID_UNITS * FP_ONE)

static int32_t axis_shape(int16_t raw, int32_t dead_zone, bool cubic)
{
    int32_t v = raw;
    const int32_t sign = v < 0 ? -1 : 1;
    if (v < 0) v = -v;
    if (v <= dead_zone) return 0;
    const int32_t n = ((v - dead_zone) * 1000) / (32767 - dead_zone);
    if (!cubic) return sign * n;
    const int32_t n2 = (n * n) / 1000;
    const int32_t n3 = (n2 * n) / 1000;
    return sign * ((35 * n + 65 * n3) / 100);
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
    const int64_t value = value_fp;
    int64_t grid = value >= 0
        ? (value + half) / GRID_FP
        : -((-value + half) / GRID_FP);
    /* Keep every representable focus coordinate exactly on the 32-unit grid. */
    if (grid > 1023)
        grid = 1023;
    else if (grid < -1024)
        grid = -1024;
    return (int32_t)(grid * GRID_FP);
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
                                 uint32_t dt_us, int32_t camera_speed,
                                 int32_t focus_speed,
                                 StrongholdRtsInputOutput *o)
{
    if (!o) return;
    *o = (StrongholdRtsInputOutput){0};
    if (!s || !p) return;
    if (dt_us > 100000u) dt_us = 100000u; /* deterministic hitch clamp */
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
    if ((o->pressed & STRONGHOLD_RTS_BUTTON_A) != 0u &&
        s->mode != STRONGHOLD_RTS_IDLE) {
        o->actions |= STRONGHOLD_RTS_ACT_CONFIRM;
        if (s->mode == STRONGHOLD_RTS_COMMAND) {
            /* Trigger modifiers are sampled in the exact A-confirm frame. */
            if (p->right_trigger >= 30u)
                o->confirm_order_mode = STRONGHOLD_RTS_ORDER_ATTACK_CHASE;
            else if (p->left_trigger >= 30u)
                o->confirm_order_mode = STRONGHOLD_RTS_ORDER_PATROL_HOLD;
            else
                o->confirm_order_mode = STRONGHOLD_RTS_ORDER_MOVE;
            s->order_mode = o->confirm_order_mode;
        }
    }
    if ((o->pressed & STRONGHOLD_RTS_BUTTON_X) != 0u &&
        s->mode == STRONGHOLD_RTS_BUILD) {
        switch (s->category) {
        case STRONGHOLD_RTS_DEFENCE:
            o->auto_template = STRONGHOLD_RTS_TEMPLATE_TOWER;
            break;
        case STRONGHOLD_RTS_FOOD:
            o->auto_template = STRONGHOLD_RTS_TEMPLATE_FARM;
            break;
        case STRONGHOLD_RTS_TROOPS:
            o->auto_template = STRONGHOLD_RTS_TEMPLATE_BARRACKS;
            break;
        case STRONGHOLD_RTS_SUPPORT:
        default:
            o->auto_template = STRONGHOLD_RTS_TEMPLATE_NONE;
            break;
        }
        if (o->auto_template != STRONGHOLD_RTS_TEMPLATE_NONE)
            o->actions |= STRONGHOLD_RTS_ACT_AUTO_TEMPLATE;
    }
    if (o->pressed & STRONGHOLD_RTS_BUTTON_BACK) o->actions |= STRONGHOLD_RTS_ACT_PAUSE_MENU;
    if (o->pressed & STRONGHOLD_RTS_BUTTON_START) o->actions |= STRONGHOLD_RTS_ACT_QUICK_SETTINGS;
    const int32_t lx = axis_shape(p->left_x, 3932, true); /* 12% */
    const int32_t ly = axis_shape(p->left_y, 3932, true);
    const int32_t rx = axis_shape(p->right_x, 2621, false); /* 8% */
    const int32_t ry = axis_shape(p->right_y, 2621, false);
    const int32_t boost = (held & (STRONGHOLD_RTS_BUTTON_LB |
                                   STRONGHOLD_RTS_BUTTON_RB)) ? 1300 : 1000;
    const int64_t camera_scale = (int64_t)camera_speed * dt_us * boost / 1000000000000;
    const int64_t focus_scale = (int64_t)focus_speed * dt_us / 1000000000;
    o->camera_dx_fp = clamp_i64((int64_t)lx * camera_scale);
    o->camera_dy_fp = clamp_i64((int64_t)ly * camera_scale);
    s->camera_x_fp = clamp_i64((int64_t)s->camera_x_fp + o->camera_dx_fp);
    s->camera_y_fp = clamp_i64((int64_t)s->camera_y_fp + o->camera_dy_fp);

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
