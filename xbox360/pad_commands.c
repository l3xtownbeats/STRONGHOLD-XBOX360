#include "pad_commands.h"
#include <string.h>
#define DOUBLE_B_WINDOW_FRAMES 12u
#define LT_TAP_MAX_FRAMES 8u
#define RS_FINE_DEADZONE_RAW 3932u
#define PAD_EVENT_MASK ((1u << STRONGHOLD_PAD_BUTTON_COUNT) - 1u)
static int16_t normalize_zoom_axis(int16_t raw)
{
    int32_t value = raw, sign = value < 0 ? -1 : 1;
    if (value < 0) value = -value;
    if ((uint32_t)value <= RS_FINE_DEADZONE_RAW) return 0;
    int32_t scaled = ((value - (int32_t)RS_FINE_DEADZONE_RAW) * 1000) /
        (32767 - (int32_t)RS_FINE_DEADZONE_RAW);
    if (scaled > 1000) scaled = 1000;
    return (int16_t)(sign * scaled);
}
static bool stick_active(const StrongholdGamepadSample *s)
{
    /* Match the mandate-aligned movement deadzones: LS=8%, RS=12%. */
    return s->left_x > 2621 || s->left_x < -2621 ||
        s->left_y > 2621 || s->left_y < -2621 ||
        s->right_x > 3932 || s->right_x < -3932 ||
        s->right_y > 3932 || s->right_y < -3932;
}
static bool single_bit(uint32_t value) { return value != 0u && (value & (value - 1u)) == 0u; }
static void suppress_lt_transition(StrongholdPadCommands *commands,
    const StrongholdGamepadSample *sample)
{
    const bool down = sample->left_trigger >= 30u;
    commands->lt_was_down = down;
    commands->lt_suppressed_until_release = down;
    if (down)
        commands->lt_fine_used = true;
}
static void fill_output(const StrongholdPadCommands *c, StrongholdPadCommandOutput *o)
{
    o->context = c->context; o->category = c->category;
    o->template_kind = c->template_kind; o->selected_group = c->selected_group;
    o->zoom_level = c->zoom_level; o->squad_type_slot = c->squad_type_slot;
    o->patrol_mode = c->patrol_mode; o->attack_mode = c->attack_mode;
}
bool stronghold_pad_commands_camera_boost(const StrongholdPadCommands *c,
    const StrongholdGamepadSample *sample)
{
    if (c == NULL || sample == NULL ||
        c->context == STRONGHOLD_PAD_CONTEXT_SQUAD ||
        c->context == STRONGHOLD_PAD_CONTEXT_MENU ||
        c->context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
        c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS)
        return false;
    /* Prevent context/action chords from also changing camera speed. */
    if ((sample->buttons & (STRONGHOLD_PAD_A | STRONGHOLD_PAD_B |
            STRONGHOLD_PAD_X | STRONGHOLD_PAD_Y | STRONGHOLD_PAD_BACK |
            STRONGHOLD_PAD_START | STRONGHOLD_PAD_DPAD_UP |
            STRONGHOLD_PAD_DPAD_DOWN | STRONGHOLD_PAD_DPAD_LEFT |
            STRONGHOLD_PAD_DPAD_RIGHT)) != 0u)
        return false;
    return (sample->buttons & (STRONGHOLD_PAD_LB | STRONGHOLD_PAD_RB)) != 0u;
}

void stronghold_pad_commands_init(StrongholdPadCommands *c, StrongholdPadContext initial)
{
    if (c == NULL) return;
    memset(c, 0, sizeof(*c)); c->context = initial; c->return_context = initial;
    c->selected_group = 1u; c->zoom_level = 1u;
}
static StrongholdBuildCategory category_from_dpad(uint32_t e)
{
    if (e & STRONGHOLD_PAD_DPAD_UP) return STRONGHOLD_BUILD_CATEGORY_DEFENSE;
    if (e & STRONGHOLD_PAD_DPAD_DOWN) return STRONGHOLD_BUILD_CATEGORY_FOOD;
    if (e & STRONGHOLD_PAD_DPAD_LEFT) return STRONGHOLD_BUILD_CATEGORY_MILITARY;
    if (e & STRONGHOLD_PAD_DPAD_RIGHT) return STRONGHOLD_BUILD_CATEGORY_SUPPORT;
    return STRONGHOLD_BUILD_CATEGORY_NONE;
}
static StrongholdTemplateKind template_for_category(StrongholdBuildCategory c)
{
    switch (c) {
    case STRONGHOLD_BUILD_CATEGORY_DEFENSE: return STRONGHOLD_TEMPLATE_TOWER;
    case STRONGHOLD_BUILD_CATEGORY_FOOD: return STRONGHOLD_TEMPLATE_FARM;
    case STRONGHOLD_BUILD_CATEGORY_MILITARY: return STRONGHOLD_TEMPLATE_BARRACKS;
    case STRONGHOLD_BUILD_CATEGORY_SUPPORT: return STRONGHOLD_TEMPLATE_WORKSHOP;
    default: return STRONGHOLD_TEMPLATE_NONE;
    }
}
void stronghold_pad_commands_update(StrongholdPadCommands *c, StrongholdGamepadState *pad,
    uint32_t frame, uint32_t selected_units, const StrongholdGamepadSample *sample,
    StrongholdPadCommandOutput *out)
{
    if (out == NULL) return;
    memset(out, 0, sizeof(*out));
    if (c == NULL || pad == NULL || sample == NULL) return;
    const uint32_t events = stronghold_gamepad_take_pressed(pad, PAD_EVENT_MASK);
    const uint32_t non_b_events = events & ~STRONGHOLD_PAD_B;
    const bool moving = stick_active(sample);
    const bool trigger = sample->left_trigger >= 30u || sample->right_trigger >= 30u;

    /* B cancel has priority; a clean double-B is the only universal reset gesture. */
    if (events & STRONGHOLD_PAD_B) {
        if (c->context == STRONGHOLD_PAD_CONTEXT_MENU ||
            c->context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
            c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS) {
            out->actions = STRONGHOLD_ACTION_MENU_BACK;
            if (c->context == STRONGHOLD_PAD_CONTEXT_PAUSE) {
                out->actions |= STRONGHOLD_ACTION_RESUME;
                c->context = c->return_context;
            }
            if (c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS)
                c->context = c->return_context;
        } else {
            const bool clean = non_b_events == 0u &&
                (pad->held & ~STRONGHOLD_PAD_B) == 0u && !moving && !trigger;
            const bool second = clean && c->b_pending &&
                (uint32_t)(frame - c->last_b_frame) <= DOUBLE_B_WINDOW_FRAMES;
            out->actions = STRONGHOLD_ACTION_CANCEL;
            if (second) {
                out->actions |= STRONGHOLD_ACTION_RESET;
                c->context = STRONGHOLD_PAD_CONTEXT_IDLE;
                c->category = STRONGHOLD_BUILD_CATEGORY_NONE;
                c->template_kind = STRONGHOLD_TEMPLATE_NONE;
                c->selected_group = 1u; c->b_pending = false;
                c->patrol_mode = false; c->attack_mode = false;
            } else {
                c->b_pending = clean; c->last_b_frame = frame;
                if (c->context == STRONGHOLD_PAD_CONTEXT_TEMPLATE) {
                    c->context = STRONGHOLD_PAD_CONTEXT_BUILD;
                    c->template_kind = STRONGHOLD_TEMPLATE_NONE;
                } else {
                    if (c->context == STRONGHOLD_PAD_CONTEXT_SQUAD) {
                        c->patrol_mode = false;
                        c->attack_mode = false;
                    }
                    c->context = STRONGHOLD_PAD_CONTEXT_IDLE;
                }
            }
        }
        suppress_lt_transition(c, sample);
        fill_output(c, out); return;
    }
    if (c->b_pending && (non_b_events != 0u ||
        (pad->held & ~STRONGHOLD_PAD_B) != 0u || moving || trigger ||
        (uint32_t)(frame - c->last_b_frame) > DOUBLE_B_WINDOW_FRAMES))
        c->b_pending = false;

    /* Screen transitions consume the full frame to avoid cross-context input leakage. */
    if (events & STRONGHOLD_PAD_BACK) {
        if (c->context == STRONGHOLD_PAD_CONTEXT_PAUSE) {
            c->context = c->return_context; out->actions = STRONGHOLD_ACTION_RESUME;
        } else if (c->context == STRONGHOLD_PAD_CONTEXT_MENU) out->actions = STRONGHOLD_ACTION_MENU_HOME;
        else if (c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS) {
            c->context = c->return_context; out->actions = STRONGHOLD_ACTION_MENU_BACK;
        } else {
            c->return_context = c->context; c->context = STRONGHOLD_PAD_CONTEXT_PAUSE;
            out->actions = STRONGHOLD_ACTION_OPEN_PAUSE;
        }
        suppress_lt_transition(c, sample);
        fill_output(c, out); return;
    }
    if (events & STRONGHOLD_PAD_START) {
        if (c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS) {
            c->context = c->return_context; out->actions = STRONGHOLD_ACTION_APPLY_SETTINGS;
        } else if (c->context == STRONGHOLD_PAD_CONTEXT_MENU) out->actions = STRONGHOLD_ACTION_CONFIRM;
        else if (c->context != STRONGHOLD_PAD_CONTEXT_PAUSE) {
            c->return_context = c->context; c->context = STRONGHOLD_PAD_CONTEXT_SETTINGS;
            out->actions = STRONGHOLD_ACTION_OPEN_SETTINGS;
        }
        suppress_lt_transition(c, sample);
        fill_output(c, out); return;
    }
    if ((events & STRONGHOLD_PAD_Y) &&
        c->context != STRONGHOLD_PAD_CONTEXT_MENU &&
        c->context != STRONGHOLD_PAD_CONTEXT_PAUSE &&
        c->context != STRONGHOLD_PAD_CONTEXT_SETTINGS) {
        c->context = c->context == STRONGHOLD_PAD_CONTEXT_SQUAD
            ? STRONGHOLD_PAD_CONTEXT_BUILD : STRONGHOLD_PAD_CONTEXT_SQUAD;
        c->template_kind = STRONGHOLD_TEMPLATE_NONE; c->b_pending = false;
        c->patrol_mode = false; c->attack_mode = false;
        out->actions = STRONGHOLD_ACTION_TOGGLE_MODE;
        suppress_lt_transition(c, sample);
        fill_output(c, out); return;
    }
    if (c->context == STRONGHOLD_PAD_CONTEXT_MENU ||
        c->context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
        c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS) {
        const uint32_t d = events & (STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_DOWN |
            STRONGHOLD_PAD_DPAD_LEFT | STRONGHOLD_PAD_DPAD_RIGHT);
        if (single_bit(d)) {
            if (d & STRONGHOLD_PAD_DPAD_UP) out->actions |= STRONGHOLD_ACTION_MENU_UP;
            if (d & STRONGHOLD_PAD_DPAD_DOWN) out->actions |= STRONGHOLD_ACTION_MENU_DOWN;
            if (d & STRONGHOLD_PAD_DPAD_LEFT) out->actions |= STRONGHOLD_ACTION_MENU_LEFT;
            if (d & STRONGHOLD_PAD_DPAD_RIGHT) out->actions |= STRONGHOLD_ACTION_MENU_RIGHT;
        }
        /* Navigation and confirm are separate actions, never one ambiguous chord. */
        if ((events & STRONGHOLD_PAD_A) && d == 0u)
            out->actions |= STRONGHOLD_ACTION_CONFIRM;
        suppress_lt_transition(c, sample);
        fill_output(c, out); return;
    }

    if (c->context == STRONGHOLD_PAD_CONTEXT_SQUAD) {
        const uint32_t groups = events & (STRONGHOLD_PAD_LB | STRONGHOLD_PAD_RB);
        const bool group_changed = single_bit(groups);
        if (group_changed && (groups & STRONGHOLD_PAD_LB)) {
            c->selected_group = (uint8_t)(c->selected_group % 4u + 1u);
            out->actions |= STRONGHOLD_ACTION_GROUP_NEXT;
        } else if (group_changed && (groups & STRONGHOLD_PAD_RB)) {
            c->selected_group = c->selected_group == 1u ? 4u : (uint8_t)(c->selected_group - 1u);
            out->actions |= STRONGHOLD_ACTION_GROUP_PREV;
        }
        const uint32_t d = events & (STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_DOWN |
            STRONGHOLD_PAD_DPAD_LEFT | STRONGHOLD_PAD_DPAD_RIGHT);
        const bool type_changed = single_bit(d);
        const bool type_input = d != 0u;
        const bool group_conflict = groups != 0u && !group_changed;
        if (type_changed) {
            if (d & STRONGHOLD_PAD_DPAD_UP) c->squad_type_slot = 1u;
            if (d & STRONGHOLD_PAD_DPAD_RIGHT) c->squad_type_slot = 2u;
            if (d & STRONGHOLD_PAD_DPAD_DOWN) c->squad_type_slot = 3u;
            if (d & STRONGHOLD_PAD_DPAD_LEFT) c->squad_type_slot = 4u;
            out->actions |= STRONGHOLD_ACTION_SQUAD_TYPE;
        }
        const bool attack = (events & STRONGHOLD_PAD_RT) != 0u;
        if (attack) {
            c->attack_mode = true;
            c->patrol_mode = false;
            out->actions |= STRONGHOLD_ACTION_ATTACK;
        }
        if (!group_changed && !group_conflict && !type_input &&
            !type_changed && !attack &&
            (events & STRONGHOLD_PAD_A) && selected_units != 0u)
            out->actions |= STRONGHOLD_ACTION_CONFIRM;
    } else {
        const uint32_t d = events & (STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_DOWN |
            STRONGHOLD_PAD_DPAD_LEFT | STRONGHOLD_PAD_DPAD_RIGHT);
        const StrongholdBuildCategory category = single_bit(d)
            ? category_from_dpad(d) : STRONGHOLD_BUILD_CATEGORY_NONE;
        if (category != STRONGHOLD_BUILD_CATEGORY_NONE) {
            c->category = category; c->context = STRONGHOLD_PAD_CONTEXT_BUILD;
            c->template_kind = STRONGHOLD_TEMPLATE_NONE;
            out->actions |= STRONGHOLD_ACTION_CATEGORY;
        } else if (d != 0u) {
            suppress_lt_transition(c, sample);
            fill_output(c, out); return; /* Reject ambiguous D-pad diagonals. */
        } else if ((events & STRONGHOLD_PAD_X) && c->context == STRONGHOLD_PAD_CONTEXT_BUILD) {
            const StrongholdTemplateKind kind = template_for_category(c->category);
            if (kind != STRONGHOLD_TEMPLATE_NONE) {
                c->template_kind = kind; c->context = STRONGHOLD_PAD_CONTEXT_TEMPLATE;
                out->actions |= STRONGHOLD_ACTION_TEMPLATE;
            }
        } else if ((events & STRONGHOLD_PAD_RT) && c->context == STRONGHOLD_PAD_CONTEXT_BUILD) {
            out->actions |= STRONGHOLD_ACTION_NEXT_BUILDING;
        } else if ((events & STRONGHOLD_PAD_A) &&
            (c->context == STRONGHOLD_PAD_CONTEXT_BUILD ||
             c->context == STRONGHOLD_PAD_CONTEXT_TEMPLATE)) {
            out->actions |= STRONGHOLD_ACTION_CONFIRM;
        }
    }

    const bool lt_down = sample->left_trigger >= 30u;
    if (c->lt_suppressed_until_release) {
        /* The trigger crossed a global transition; require a full release. */
        c->lt_was_down = lt_down;
        if (!lt_down) {
            c->lt_suppressed_until_release = false;
            c->lt_fine_used = false;
            c->lt_down_frame = frame;
        }
    } else {
        /* LT tap: zoom preset outside SQUAD, Patrol/Hold inside SQUAD.
           LT hold + RS-Y: fine zoom; host excludes RS-Y from camera movement. */
        if (lt_down && !c->lt_was_down) {
            c->lt_down_frame = frame; c->lt_fine_used = false;
        }
        if (lt_down && (uint32_t)(frame - c->lt_down_frame) > LT_TAP_MAX_FRAMES) {
            const int16_t axis = normalize_zoom_axis(sample->right_y);
            if (axis != 0) {
                out->actions |= STRONGHOLD_ACTION_ZOOM_FINE;
                out->actions &= ~STRONGHOLD_ACTION_CONFIRM;
                out->zoom_axis_q1000 = (int16_t)-axis;
                out->consume_right_y_for_zoom = true; c->lt_fine_used = true;
            }
        }
        if (!lt_down && c->lt_was_down && !c->lt_fine_used &&
            (uint32_t)(frame - c->lt_down_frame) <= LT_TAP_MAX_FRAMES) {
            if (c->context == STRONGHOLD_PAD_CONTEXT_SQUAD) {
                c->patrol_mode = !c->patrol_mode;
                if (c->patrol_mode) c->attack_mode = false;
                out->actions |= STRONGHOLD_ACTION_PATROL_HOLD;
            } else {
                c->zoom_level = (uint8_t)((c->zoom_level + 1u) % 3u);
                out->actions |= STRONGHOLD_ACTION_ZOOM_CYCLE;
            }
            out->actions &= ~STRONGHOLD_ACTION_CONFIRM;
        }
        c->lt_was_down = lt_down;
    }
    out->camera_boost = stronghold_pad_commands_camera_boost(c, sample);
    fill_output(c, out);
}
bool stronghold_pad_commands_will_consume_right_y(
    const StrongholdPadCommands *commands, uint32_t frame_number,
    const StrongholdGamepadSample *sample)
{
    if (commands == NULL || sample == NULL || sample->left_trigger < 30u ||
        commands->lt_suppressed_until_release || !commands->lt_was_down ||
        (uint32_t)(frame_number - commands->lt_down_frame) <= LT_TAP_MAX_FRAMES)
        return false;
    const int32_t y = sample->right_y;
    return y > (int32_t)RS_FINE_DEADZONE_RAW ||
           y < -(int32_t)RS_FINE_DEADZONE_RAW;
}
void stronghold_pad_commands_build_result(StrongholdPadCommands *c, bool committed)
{
    if (c == NULL || !committed || c->context != STRONGHOLD_PAD_CONTEXT_TEMPLATE) return;
    c->context = STRONGHOLD_PAD_CONTEXT_BUILD; c->template_kind = STRONGHOLD_TEMPLATE_NONE;
}
