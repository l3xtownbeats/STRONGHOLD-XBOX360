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
static uint8_t group_from_direction(uint32_t direction)
{
    if (direction == STRONGHOLD_PAD_DPAD_UP) return 1u;
    if (direction == STRONGHOLD_PAD_DPAD_RIGHT) return 2u;
    if (direction == STRONGHOLD_PAD_DPAD_DOWN) return 3u;
    if (direction == STRONGHOLD_PAD_DPAD_LEFT) return 4u;
    return 0u;
}

static uint32_t menu_action_from_direction(uint32_t direction)
{
    if (direction == STRONGHOLD_PAD_DPAD_UP) return STRONGHOLD_ACTION_MENU_UP;
    if (direction == STRONGHOLD_PAD_DPAD_DOWN) return STRONGHOLD_ACTION_MENU_DOWN;
    if (direction == STRONGHOLD_PAD_DPAD_LEFT) return STRONGHOLD_ACTION_MENU_LEFT;
    if (direction == STRONGHOLD_PAD_DPAD_RIGHT) return STRONGHOLD_ACTION_MENU_RIGHT;
    return 0u;
}

static int32_t trigger_axis_q1000(const StrongholdGamepadSample *sample)
{
    const int32_t deadzone = 18;
    int32_t left = sample->left_trigger;
    int32_t right = sample->right_trigger;
    left = left <= deadzone ? 0 : ((left - deadzone) * 1000) / (255 - deadzone);
    right = right <= deadzone ? 0 : ((right - deadzone) * 1000) / (255 - deadzone);
    return right - left;
}

void stronghold_pad_commands_update(StrongholdPadCommands *c, StrongholdGamepadState *pad,
    uint32_t frame, uint32_t selected_units, const StrongholdGamepadSample *sample,
    StrongholdPadCommandOutput *out)
{
    if (out == NULL) return;
    memset(out, 0, sizeof(*out));
    if (c == NULL || pad == NULL || sample == NULL) return;

    const uint32_t events = stronghold_gamepad_take_pressed(pad, PAD_EVENT_MASK);
    const uint32_t dpad_mask = STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_DOWN |
        STRONGHOLD_PAD_DPAD_LEFT | STRONGHOLD_PAD_DPAD_RIGHT;
    const uint32_t dpad_events = events & dpad_mask;
    const uint32_t dpad_held = pad->held & dpad_mask;
    (void)selected_units;

    /* B is always a single, predictable cancel/back action. No double-tap reset. */
    if ((events & STRONGHOLD_PAD_B) != 0u) {
        c->pending_group_direction = 0u;
        c->group_hold_fired = false;
        if (c->context == STRONGHOLD_PAD_CONTEXT_PAUSE) {
            out->actions = STRONGHOLD_ACTION_RESUME;
            c->context = c->return_context;
        } else if (c->context == STRONGHOLD_PAD_CONTEXT_MENU ||
                   c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS ||
                   c->context == STRONGHOLD_PAD_CONTEXT_MAP) {
            out->actions = STRONGHOLD_ACTION_MENU_BACK;
            c->context = c->return_context;
        } else {
            out->actions = STRONGHOLD_ACTION_CANCEL;
        }
        fill_output(c, out);
        return;
    }

    /* Start is pause; a second Start resumes. */
    if ((events & STRONGHOLD_PAD_START) != 0u) {
        c->pending_group_direction = 0u;
        c->group_hold_fired = false;
        if (c->context == STRONGHOLD_PAD_CONTEXT_PAUSE) {
            out->actions = STRONGHOLD_ACTION_RESUME;
            c->context = c->return_context;
        } else {
            c->return_context = c->context;
            c->context = STRONGHOLD_PAD_CONTEXT_PAUSE;
            out->actions = STRONGHOLD_ACTION_OPEN_PAUSE;
        }
        fill_output(c, out);
        return;
    }

    /* Back opens the mission/map overview; Back again closes it. */
    if ((events & STRONGHOLD_PAD_BACK) != 0u) {
        c->pending_group_direction = 0u;
        c->group_hold_fired = false;
        if (c->context == STRONGHOLD_PAD_CONTEXT_MAP) {
            out->actions = STRONGHOLD_ACTION_MENU_BACK;
            c->context = c->return_context;
        } else if (c->context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
                   c->context == STRONGHOLD_PAD_CONTEXT_MENU ||
                   c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS) {
            out->actions = STRONGHOLD_ACTION_MENU_BACK;
            c->context = c->return_context;
        } else {
            c->return_context = c->context;
            c->context = STRONGHOLD_PAD_CONTEXT_MAP;
            out->actions = STRONGHOLD_ACTION_OPEN_MAP;
        }
        fill_output(c, out);
        return;
    }

    /* In menus, the D-pad navigates and A confirms. In the world, A/X are
     * reserved exclusively for the native guest's left/right mouse buttons. */
    if (c->context == STRONGHOLD_PAD_CONTEXT_MENU ||
        c->context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
        c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS ||
        c->context == STRONGHOLD_PAD_CONTEXT_MAP) {
        if (single_bit(dpad_events))
            out->actions |= menu_action_from_direction(dpad_events);
        if ((events & STRONGHOLD_PAD_A) != 0u && dpad_events == 0u)
            out->actions |= STRONGHOLD_ACTION_CONFIRM;
        fill_output(c, out);
        return;
    }

    /* Y is a direct stop command. It never switches construction/unit modes. */
    if ((events & STRONGHOLD_PAD_Y) != 0u)
        out->actions |= STRONGHOLD_ACTION_STOP;

    /* Shoulder buttons step through saved groups; they never accelerate the camera. */
    const uint32_t shoulders = events & (STRONGHOLD_PAD_LB | STRONGHOLD_PAD_RB);
    if (single_bit(shoulders)) {
        if ((shoulders & STRONGHOLD_PAD_LB) != 0u) {
            c->selected_group = c->selected_group == 1u ? 4u :
                (uint8_t)(c->selected_group - 1u);
            out->actions |= STRONGHOLD_ACTION_GROUP_PREV;
        } else {
            c->selected_group = (uint8_t)(c->selected_group % 4u + 1u);
            out->actions |= STRONGHOLD_ACTION_GROUP_NEXT;
        }
    }

    /* R3 recentres the view. */
    if ((events & STRONGHOLD_PAD_R3) != 0u)
        out->actions |= STRONGHOLD_ACTION_CENTER_CAMERA;

    /* A D-pad tap recalls one of four groups; holding it for 18 frames assigns
     * the current selection. Ambiguous diagonals/chords are rejected. */
    if (dpad_events != 0u) {
        if (single_bit(dpad_events) && c->pending_group_direction == 0u) {
            c->pending_group_direction = (uint8_t)group_from_direction(dpad_events);
            c->group_press_frame = frame;
            c->group_hold_fired = false;
        } else {
            c->pending_group_direction = 0u;
            c->group_hold_fired = false;
        }
    }
    if (c->pending_group_direction != 0u) {
        const uint32_t pending_mask =
            c->pending_group_direction == 1u ? STRONGHOLD_PAD_DPAD_UP :
            c->pending_group_direction == 2u ? STRONGHOLD_PAD_DPAD_RIGHT :
            c->pending_group_direction == 3u ? STRONGHOLD_PAD_DPAD_DOWN :
            STRONGHOLD_PAD_DPAD_LEFT;
        if (!single_bit(dpad_held) && dpad_held != 0u) {
            c->pending_group_direction = 0u;
            c->group_hold_fired = false;
        } else if ((dpad_held & pending_mask) != 0u) {
            if (!c->group_hold_fired &&
                (uint32_t)(frame - c->group_press_frame) >= 18u) {
                c->selected_group = c->pending_group_direction;
                out->actions |= STRONGHOLD_ACTION_GROUP_ASSIGN;
                c->group_hold_fired = true;
            }
        } else if ((pad->released & pending_mask) != 0u || dpad_held == 0u) {
            if (!c->group_hold_fired) {
                c->selected_group = c->pending_group_direction;
                out->actions |= STRONGHOLD_ACTION_GROUP_SELECT;
            }
            c->pending_group_direction = 0u;
            c->group_hold_fired = false;
        }
    }

    /* Analog triggers drive continuous zoom at a bounded, predictable rate.
     * Each generated event is one native Windows wheel notch (120 units).
     * At full pressure this yields approximately four notches per 60 frames. */
    const int32_t zoom_axis = trigger_axis_q1000(sample);
    if (zoom_axis == 0) {
        if (sample->left_trigger <= 18u && sample->right_trigger <= 18u)
            c->zoom_accumulator_q1000 = 0;
    } else {
        c->zoom_accumulator_q1000 += zoom_axis * 8;
        if (c->zoom_accumulator_q1000 >= 120000) {
            c->zoom_accumulator_q1000 -= 120000;
            out->actions |= STRONGHOLD_ACTION_ZOOM_FINE;
            out->zoom_axis_q1000 = 1000;
        } else if (c->zoom_accumulator_q1000 <= -120000) {
            c->zoom_accumulator_q1000 += 120000;
            out->actions |= STRONGHOLD_ACTION_ZOOM_FINE;
            out->zoom_axis_q1000 = -1000;
        }
    }

    fill_output(c, out);
}

bool stronghold_pad_commands_will_consume_right_y(
    const StrongholdPadCommands *commands, uint32_t frame_number,
    const StrongholdGamepadSample *sample)
{
    (void)commands;
    (void)frame_number;
    (void)sample;
    return false;
}
void stronghold_pad_commands_build_result(StrongholdPadCommands *c, bool committed)
{
    if (c == NULL || !committed || c->context != STRONGHOLD_PAD_CONTEXT_TEMPLATE) return;
    c->context = STRONGHOLD_PAD_CONTEXT_BUILD; c->template_kind = STRONGHOLD_TEMPLATE_NONE;
}
