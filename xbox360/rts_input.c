#include "rts_input.h"

#include <limits.h>
#include <stddef.h>

#define GRID_FP (32 * 65536)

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

static void update_motion(
    StrongholdRtsInputState *s,
    const StrongholdRtsPadSample *p,
    uint32_t dt_us,
    int32_t camera_speed,
    int32_t focus_speed,
    uint32_t held,
    StrongholdRtsInputOutput *o)
{
    const int32_t lx = axis_shape(p->left_x, 3932, true);  /* 12% radial axis */
    const int32_t ly = axis_shape(p->left_y, 3932, true);
    const int32_t rx = axis_shape(p->right_x, 2621, false); /* 8% */
    const int32_t ry = axis_shape(p->right_y, 2621, false);
    const int32_t boost = (held & (STRONGHOLD_RTS_BUTTON_LB |
                                   STRONGHOLD_RTS_BUTTON_RB)) ? 1300 : 1000;
    const int64_t camera_scale =
        (int64_t)camera_speed * dt_us * boost / 1000000000000;
    const int64_t focus_scale =
        (int64_t)focus_speed * dt_us / 1000000000;

    o->camera_dx_fp = clamp_i64((int64_t)lx * camera_scale);
    o->camera_dy_fp = clamp_i64((int64_t)ly * camera_scale);
    s->camera_x_fp = clamp_i64((int64_t)s->camera_x_fp + o->camera_dx_fp);
    s->camera_y_fp = clamp_i64((int64_t)s->camera_y_fp + o->camera_dy_fp);

    if (s->mode != STRONGHOLD_RTS_IDLE) {
        o->focus_dx_fp = clamp_i64((int64_t)rx * focus_scale);
        o->focus_dy_fp = clamp_i64((int64_t)ry * focus_scale);
        s->focus_x_fp = snap_grid(
            clamp_i64((int64_t)s->focus_x_fp + o->focus_dx_fp));
        s->focus_y_fp = snap_grid(
            clamp_i64((int64_t)s->focus_y_fp + o->focus_dy_fp));
        o->focus_active = true;
    }
    o->focus_grid_x = s->focus_x_fp / GRID_FP;
    o->focus_grid_y = s->focus_y_fp / GRID_FP;
}

void stronghold_rts_input_update_context(
    StrongholdRtsInputState *s,
    const StrongholdRtsPadSample *p,
    uint32_t dt_us,
    int32_t camera_speed,
    int32_t focus_speed,
    bool gameplay_context_active,
    StrongholdRtsInputOutput *o)
{
    if (o == NULL) return;
    *o = (StrongholdRtsInputOutput){0};
    if (s == NULL || p == NULL) return;

    if (dt_us > 100000u)
        dt_us = 100000u;

    const uint32_t held = p->buttons |
        (p->left_trigger >= 30u ? (1u << 15) : 0u) |
        (p->right_trigger >= 30u ? (1u << 16) : 0u);
    const uint32_t pressed = held & ~s->previous_buttons;
    s->previous_buttons = held;

    if (!gameplay_context_active) {
        o->focus_grid_x = s->focus_x_fp / GRID_FP;
        o->focus_grid_y = s->focus_y_fp / GRID_FP;
        return;
    }
    o->pressed = pressed;

    /* Highest priority: B cancels the current RTS mode and suppresses peers. */
    if ((pressed & STRONGHOLD_RTS_BUTTON_B) != 0u) {
        s->mode = STRONGHOLD_RTS_IDLE;
        o->actions = STRONGHOLD_RTS_ACT_CANCEL;
        o->focus_grid_x = s->focus_x_fp / GRID_FP;
        o->focus_grid_y = s->focus_y_fp / GRID_FP;
        return;
    }

    /* Back/Start take ownership of the frame; no gameplay command leaks through. */
    if ((pressed & STRONGHOLD_RTS_BUTTON_BACK) != 0u) {
        o->actions = STRONGHOLD_RTS_ACT_PAUSE_MENU;
        o->focus_grid_x = s->focus_x_fp / GRID_FP;
        o->focus_grid_y = s->focus_y_fp / GRID_FP;
        return;
    }
    if ((pressed & STRONGHOLD_RTS_BUTTON_START) != 0u) {
        o->actions = STRONGHOLD_RTS_ACT_QUICK_SETTINGS;
        o->focus_grid_x = s->focus_x_fp / GRID_FP;
        o->focus_grid_y = s->focus_y_fp / GRID_FP;
        return;
    }

    /* A mode transition owns its frame; simultaneous A/D-pad/X are ignored. */
    if ((pressed & STRONGHOLD_RTS_BUTTON_Y) != 0u) {
        s->mode = s->mode == STRONGHOLD_RTS_BUILD
            ? STRONGHOLD_RTS_COMMAND : STRONGHOLD_RTS_BUILD;
        o->actions = STRONGHOLD_RTS_ACT_MODE_CHANGED;
        o->focus_grid_x = s->focus_x_fp / GRID_FP;
        o->focus_grid_y = s->focus_y_fp / GRID_FP;
        return;
    }

    bool suppress_confirm = false;
    const uint32_t dpad_mask =
        STRONGHOLD_RTS_BUTTON_UP | STRONGHOLD_RTS_BUTTON_DOWN |
        STRONGHOLD_RTS_BUTTON_LEFT | STRONGHOLD_RTS_BUTTON_RIGHT;
    const bool dpad_pressed = (pressed & dpad_mask) != 0u;

    /* D-pad category changes are legal only in BUILD and consume the frame. */
    if (s->mode == STRONGHOLD_RTS_BUILD && dpad_pressed) {
        if ((pressed & STRONGHOLD_RTS_BUTTON_UP) != 0u)
            s->category = STRONGHOLD_RTS_DEFENCE;
        else if ((pressed & STRONGHOLD_RTS_BUTTON_DOWN) != 0u)
            s->category = STRONGHOLD_RTS_FOOD;
        else if ((pressed & STRONGHOLD_RTS_BUTTON_LEFT) != 0u)
            s->category = STRONGHOLD_RTS_TROOPS;
        else
            s->category = STRONGHOLD_RTS_SUPPORT;
        o->actions |= STRONGHOLD_RTS_ACT_CATEGORY_CHANGED;
        suppress_confirm = true;
    } else if (s->mode == STRONGHOLD_RTS_COMMAND && dpad_pressed) {
        /* Squad tap/hold routing is handled by pad_commands, not categories. */
        suppress_confirm = true;
    }

    /* LB/RB select control groups only in COMMAND. Else they remain camera boost. */
    if (s->mode == STRONGHOLD_RTS_COMMAND &&
        (pressed & STRONGHOLD_RTS_BUTTON_LB) != 0u) {
        s->selected_group = (uint8_t)((s->selected_group + 1u) & 3u);
        o->actions |= STRONGHOLD_RTS_ACT_GROUP_CHANGED;
        suppress_confirm = true;
    }
    if (s->mode == STRONGHOLD_RTS_COMMAND &&
        (pressed & STRONGHOLD_RTS_BUTTON_RB) != 0u) {
        s->selected_group = (uint8_t)((s->selected_group + 3u) & 3u);
        o->actions |= STRONGHOLD_RTS_ACT_GROUP_CHANGED;
        suppress_confirm = true;
    }

    if (!suppress_confirm &&
        (pressed & STRONGHOLD_RTS_BUTTON_A) != 0u &&
        s->mode != STRONGHOLD_RTS_IDLE) {
        o->actions |= STRONGHOLD_RTS_ACT_CONFIRM;
        if (s->mode == STRONGHOLD_RTS_COMMAND) {
            /* Triggers are modifiers only on an A-confirm frame; RT has priority. */
            if (p->right_trigger >= 30u)
                o->confirm_order_mode = STRONGHOLD_RTS_ORDER_ATTACK_CHASE;
            else if (p->left_trigger >= 30u)
                o->confirm_order_mode = STRONGHOLD_RTS_ORDER_PATROL_HOLD;
            else
                o->confirm_order_mode = STRONGHOLD_RTS_ORDER_MOVE;
            s->order_mode = o->confirm_order_mode;
        }
    }

    if (!suppress_confirm &&
        (pressed & STRONGHOLD_RTS_BUTTON_X) != 0u &&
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

    update_motion(s, p, dt_us, camera_speed, focus_speed, held, o);
}

void stronghold_rts_input_update(StrongholdRtsInputState *s,
                                 const StrongholdRtsPadSample *p,
                                 uint32_t dt_us, int32_t camera_speed,
                                 int32_t focus_speed,
                                 StrongholdRtsInputOutput *o)
{
    stronghold_rts_input_update_context(
        s, p, dt_us, camera_speed, focus_speed, true, o);
}
