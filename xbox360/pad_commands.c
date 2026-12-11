#include "pad_commands.h"
#include <string.h>
#define PAD_EVENT_MASK ((1u << STRONGHOLD_PAD_BUTTON_COUNT) - 1u)
static bool single_bit(uint32_t value) { return value != 0u && (value & (value - 1u)) == 0u; }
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
void stronghold_pad_commands_set_context(
    StrongholdPadCommands *commands, StrongholdPadContext context)
{
    if (commands == NULL || context > STRONGHOLD_PAD_CONTEXT_MAP)
        return;
    if (commands->context != context) {
        commands->context = context;
        commands->zoom_accumulator_q1000 = 0;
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
    /* LT is also the natural Shift modifier for adding/removing selection.
     * When a click/drag or LT+D-pad group assignment is active, do not zoom. */
    const uint32_t modifier_actions = STRONGHOLD_PAD_A |
        STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_DOWN |
        STRONGHOLD_PAD_DPAD_LEFT | STRONGHOLD_PAD_DPAD_RIGHT;
    int32_t left = (sample->buttons & modifier_actions) != 0u
        ? 0 : sample->left_trigger;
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
    (void)frame;
    (void)selected_units;

    /* B is always a single, predictable cancel/back action. No double-tap reset. */
    if ((events & STRONGHOLD_PAD_B) != 0u) {
        c->zoom_accumulator_q1000 = 0;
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
        c->zoom_accumulator_q1000 = 0;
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
        c->zoom_accumulator_q1000 = 0;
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
        c->zoom_accumulator_q1000 = 0;
        if (single_bit(dpad_events))
            out->actions |= menu_action_from_direction(dpad_events);
        const uint32_t menu_shoulders =
            events & (STRONGHOLD_PAD_LB | STRONGHOLD_PAD_RB);
        if (single_bit(menu_shoulders))
            out->actions |= (menu_shoulders & STRONGHOLD_PAD_RB) != 0u
                ? STRONGHOLD_ACTION_MENU_RIGHT
                : STRONGHOLD_ACTION_MENU_LEFT;
        if ((events & STRONGHOLD_PAD_A) != 0u && dpad_events == 0u)
            out->actions |= STRONGHOLD_ACTION_CONFIRM;
        fill_output(c, out);
        return;
    }

    /* Y is a direct stop command. It never switches construction/unit modes. */
    if ((events & STRONGHOLD_PAD_Y) != 0u)
        out->actions |= STRONGHOLD_ACTION_STOP;

    /* Shoulders keep one simple meaning: previous/next item in the
     * currently visible panel. In battle that is a saved army group; while
     * building it is a building category; in menus it is a tab. */
    const uint32_t shoulders = events & (STRONGHOLD_PAD_LB | STRONGHOLD_PAD_RB);
    if (single_bit(shoulders)) {
        const bool next = (shoulders & STRONGHOLD_PAD_RB) != 0u;
        if (c->context == STRONGHOLD_PAD_CONTEXT_BUILD ||
            c->context == STRONGHOLD_PAD_CONTEXT_TEMPLATE) {
            if (next) {
                c->category = c->category >= STRONGHOLD_BUILD_CATEGORY_SUPPORT
                    ? STRONGHOLD_BUILD_CATEGORY_DEFENSE
                    : (StrongholdBuildCategory)(c->category + 1);
            } else {
                c->category = c->category <= STRONGHOLD_BUILD_CATEGORY_DEFENSE
                    ? STRONGHOLD_BUILD_CATEGORY_SUPPORT
                    : (StrongholdBuildCategory)(c->category - 1);
            }
            out->actions |= STRONGHOLD_ACTION_CATEGORY;
        } else if (c->context == STRONGHOLD_PAD_CONTEXT_MENU ||
                   c->context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
                   c->context == STRONGHOLD_PAD_CONTEXT_SETTINGS ||
                   c->context == STRONGHOLD_PAD_CONTEXT_MAP) {
            out->actions |= next
                ? STRONGHOLD_ACTION_MENU_RIGHT
                : STRONGHOLD_ACTION_MENU_LEFT;
        } else if (next) {
            c->selected_group = (uint8_t)(c->selected_group % 10u + 1u);
            out->actions |= STRONGHOLD_ACTION_GROUP_NEXT;
        } else {
            c->selected_group = c->selected_group == 1u ? 10u :
                (uint8_t)(c->selected_group - 1u);
            out->actions |= STRONGHOLD_ACTION_GROUP_PREV;
        }
    }

    /* R3 recentres the view. */
    if ((events & STRONGHOLD_PAD_R3) != 0u)
        out->actions |= STRONGHOLD_ACTION_CENTER_CAMERA;

    /* A D-pad tap recalls a quick group. Holding LT while tapping the same
     * direction assigns the current selection to that group. This is immediate,
     * discoverable and has no long-press timing ambiguity. */
    if (single_bit(dpad_events)) {
        const uint8_t group = group_from_direction(dpad_events);
        if (group != 0u) {
            c->selected_group = group;
            out->actions |= (pad->held & STRONGHOLD_PAD_LT) != 0u
                ? STRONGHOLD_ACTION_GROUP_ASSIGN
                : STRONGHOLD_ACTION_GROUP_SELECT;
        }
    }

    /* Analog triggers drive continuous zoom at a bounded, predictable rate.
     * Each generated event is one native Windows wheel notch (120 units).
     * At full pressure this yields approximately four notches per 60 frames. */
    const int32_t zoom_axis = trigger_axis_q1000(sample);
    if (zoom_axis == 0) {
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
