#include "pad_commands.h"

#include <stddef.h>
#include <string.h>

static const uint32_t kDpadMask =
    STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_DOWN |
    STRONGHOLD_PAD_DPAD_LEFT | STRONGHOLD_PAD_DPAD_RIGHT;

static void publish_state(
    const StrongholdPadCommands *commands,
    StrongholdPadCommandOutput *output)
{
    output->mode = commands->mode;
    output->category = commands->category;
    output->order_mode = commands->order_mode;
    output->squad_slot = (uint8_t)(commands->selected_group + 1u);
}

static bool stick_active(const StrongholdGamepadSample *sample)
{
    const int64_t lx = sample->left_x;
    const int64_t ly = sample->left_y;
    const int64_t rx = sample->right_x;
    const int64_t ry = sample->right_y;
    const int64_t threshold = 2621; /* 8% radial activity threshold */
    const int64_t threshold_sq = threshold * threshold;
    const int64_t left_sq = lx * lx + ly * ly;
    const int64_t right_sq = rx * rx + ry * ry;
    return left_sq >= threshold_sq || right_sq >= threshold_sq;
}

static bool non_b_activity(
    const StrongholdGamepadState *pad,
    const StrongholdGamepadSample *sample)
{
    return (pad->pressed & ~STRONGHOLD_PAD_B) != 0u ||
        (pad->held & ~STRONGHOLD_PAD_B) != 0u ||
        sample->left_trigger >= 30u || sample->right_trigger >= 30u ||
        stick_active(sample);
}

static void enter_mode(
    StrongholdPadCommands *commands,
    StrongholdControlMode mode,
    StrongholdPadCommandOutput *output)
{
    if (commands->mode == mode)
        return;
    commands->mode = mode;
    output->actions |= STRONGHOLD_ACTION_MODE_CHANGED;
}

static void clear_quick_cancel(StrongholdPadCommands *commands)
{
    commands->mode = STRONGHOLD_CONTROL_IDLE;
    commands->category = STRONGHOLD_BUILD_DEFENCE;
    commands->order_mode = STRONGHOLD_SQUAD_HOLD;
    commands->selected_group = 0u;
    commands->b_tap_pending = false;
    commands->b_tap_eligible = false;
    commands->lt_tracking = false;
    commands->lt_fine_used = false;
}

void stronghold_pad_commands_init(StrongholdPadCommands *commands)
{
    if (commands == NULL)
        return;
    memset(commands, 0, sizeof(*commands));
    commands->mode = STRONGHOLD_CONTROL_IDLE;
    commands->category = STRONGHOLD_BUILD_DEFENCE;
    commands->order_mode = STRONGHOLD_SQUAD_HOLD;
}

void stronghold_pad_commands_set_mode(
    StrongholdPadCommands *commands,
    StrongholdControlMode mode)
{
    if (commands == NULL)
        return;
    if (mode < STRONGHOLD_CONTROL_IDLE || mode > STRONGHOLD_CONTROL_MENU)
        mode = STRONGHOLD_CONTROL_IDLE;
    commands->mode = mode;
    commands->b_tap_pending = false;
    commands->lt_tracking = false;
    commands->lt_fine_used = false;
}

void stronghold_pad_commands_update(
    StrongholdPadCommands *commands,
    const StrongholdGamepadState *pad,
    uint64_t simulation_frame,
    const StrongholdGamepadSample *sample,
    StrongholdPadCommandOutput *output)
{
    if (output == NULL)
        return;
    memset(output, 0, sizeof(*output));
    if (commands == NULL || pad == NULL || sample == NULL)
        return;

    if (commands->has_frame && simulation_frame <= commands->last_frame) {
        /* Duplicate/out-of-order ticks cannot advance gesture timers. */
        commands->b_tap_pending = false;
        commands->lt_tracking = false;
        publish_state(commands, output);
        return;
    }
    commands->last_frame = simulation_frame;
    commands->has_frame = true;

    const bool other_activity = non_b_activity(pad, sample);
    if (commands->b_tap_pending && other_activity) {
        commands->b_tap_eligible = false;
        commands->b_tap_pending = false;
    }

    /* Menu routing owns D-pad/A/B/Back/Start; no gameplay command leaks through. */
    if (commands->mode == STRONGHOLD_CONTROL_MENU) {
        const uint32_t directions = pad->pressed & kDpadMask;
        /* Any D-pad edge owns this frame, including diagonals plus A. */
        if (directions != 0u) {
            if ((directions & STRONGHOLD_PAD_DPAD_UP) != 0u) output->menu_y = -1;
            if ((directions & STRONGHOLD_PAD_DPAD_DOWN) != 0u) output->menu_y = 1;
            if ((directions & STRONGHOLD_PAD_DPAD_LEFT) != 0u) output->menu_x = -1;
            if ((directions & STRONGHOLD_PAD_DPAD_RIGHT) != 0u) output->menu_x = 1;
            output->actions |= STRONGHOLD_ACTION_MENU_NAVIGATE;
        } else if ((pad->pressed & STRONGHOLD_PAD_BACK) != 0u) {
            output->actions |= STRONGHOLD_ACTION_MENU_ROOT;
        } else if ((pad->pressed & STRONGHOLD_PAD_B) != 0u) {
            output->actions |= STRONGHOLD_ACTION_MENU_BACK;
        } else if ((pad->pressed & STRONGHOLD_PAD_START) != 0u) {
            output->actions |= STRONGHOLD_ACTION_MENU_APPLY;
        } else if ((pad->pressed & STRONGHOLD_PAD_LB) != 0u) {
            output->actions |= STRONGHOLD_ACTION_MENU_PREVIOUS_PAGE;
        } else if ((pad->pressed & STRONGHOLD_PAD_RB) != 0u) {
            output->actions |= STRONGHOLD_ACTION_MENU_NEXT_PAGE;
        } else if ((pad->pressed & STRONGHOLD_PAD_A) != 0u) {
            output->actions |= STRONGHOLD_ACTION_MENU_CONFIRM;
        }
        publish_state(commands, output);
        return;
    }

    /* Global menu commands precede gameplay; contradictory Back+Start is rejected. */
    if ((pad->pressed & (STRONGHOLD_PAD_BACK | STRONGHOLD_PAD_START)) ==
        (STRONGHOLD_PAD_BACK | STRONGHOLD_PAD_START)) {
        publish_state(commands, output);
        return;
    }
    if ((pad->pressed & STRONGHOLD_PAD_BACK) != 0u) {
        output->actions |= STRONGHOLD_ACTION_PAUSE_MENU;
        enter_mode(commands, STRONGHOLD_CONTROL_MENU, output);
        commands->b_tap_pending = false;
        publish_state(commands, output);
        return;
    }
    if ((pad->pressed & STRONGHOLD_PAD_START) != 0u) {
        output->actions |= STRONGHOLD_ACTION_QUICK_SETTINGS;
        enter_mode(commands, STRONGHOLD_CONTROL_MENU, output);
        commands->b_tap_pending = false;
        publish_state(commands, output);
        return;
    }

    /* B wins over every gameplay action. A clean second tap within 12 frames
       performs a universal reset; any intervening input invalidates the pair. */
    if ((pad->pressed & STRONGHOLD_PAD_B) != 0u) {
        if (commands->b_tap_pending && commands->b_tap_eligible &&
            simulation_frame >= commands->last_b_frame &&
            simulation_frame - commands->last_b_frame <=
                STRONGHOLD_DOUBLE_B_MAX_FRAMES) {
            const bool mode_was_active =
                commands->mode != STRONGHOLD_CONTROL_IDLE;
            clear_quick_cancel(commands);
            output->actions |= STRONGHOLD_ACTION_QUICK_CANCEL;
            if (mode_was_active)
                output->actions |= STRONGHOLD_ACTION_MODE_CHANGED;
        } else {
            commands->b_tap_pending = true;
            commands->b_tap_eligible = !other_activity;
            commands->last_b_frame = simulation_frame;
            output->actions |= STRONGHOLD_ACTION_CANCEL;
            if (commands->mode == STRONGHOLD_CONTROL_TEMPLATE)
                enter_mode(commands, STRONGHOLD_CONTROL_BUILD, output);
            else if (commands->mode == STRONGHOLD_CONTROL_BUILD ||
                     commands->mode == STRONGHOLD_CONTROL_SQUAD)
                enter_mode(commands, STRONGHOLD_CONTROL_IDLE, output);
        }
        publish_state(commands, output);
        return;
    }
    if (commands->b_tap_pending &&
        simulation_frame - commands->last_b_frame >
            STRONGHOLD_DOUBLE_B_MAX_FRAMES) {
        commands->b_tap_pending = false;
        commands->b_tap_eligible = false;
    }

    bool context_changed = false;
    const uint32_t directions = pad->pressed & kDpadMask;
    if (commands->mode != STRONGHOLD_CONTROL_SQUAD &&
        directions != 0u && (directions & (directions - 1u)) == 0u) {
        if (directions == STRONGHOLD_PAD_DPAD_UP)
            commands->category = STRONGHOLD_BUILD_DEFENCE;
        else if (directions == STRONGHOLD_PAD_DPAD_DOWN)
            commands->category = STRONGHOLD_BUILD_FOOD;
        else if (directions == STRONGHOLD_PAD_DPAD_LEFT)
            commands->category = STRONGHOLD_BUILD_TROOPS;
        else
            commands->category = STRONGHOLD_BUILD_SUPPORT;
        output->actions |= STRONGHOLD_ACTION_CATEGORY_CHANGED;
        enter_mode(commands, STRONGHOLD_CONTROL_BUILD, output);
        context_changed = true;
    }

    if (!context_changed && (pad->pressed & STRONGHOLD_PAD_Y) != 0u) {
        enter_mode(commands,
            commands->mode == STRONGHOLD_CONTROL_SQUAD
                ? STRONGHOLD_CONTROL_BUILD : STRONGHOLD_CONTROL_SQUAD,
            output);
        context_changed = true;
    }

    if (!context_changed && (pad->pressed & STRONGHOLD_PAD_X) != 0u &&
        commands->mode == STRONGHOLD_CONTROL_BUILD) {
        enter_mode(commands, STRONGHOLD_CONTROL_TEMPLATE, output);
        output->actions |= STRONGHOLD_ACTION_AUTO_TEMPLATE;
        context_changed = true;
    }

    if (commands->mode == STRONGHOLD_CONTROL_SQUAD) {
        const bool lb = (pad->pressed & STRONGHOLD_PAD_LB) != 0u;
        const bool rb = (pad->pressed & STRONGHOLD_PAD_RB) != 0u;
        if (lb != rb) {
            if (lb) {
                commands->selected_group =
                    (uint8_t)((commands->selected_group + 1u) & 3u);
                output->actions |= STRONGHOLD_ACTION_NEXT_GROUP;
            } else {
                commands->selected_group =
                    (uint8_t)((commands->selected_group + 3u) & 3u);
                output->actions |= STRONGHOLD_ACTION_PREVIOUS_GROUP;
            }
            context_changed = true;
        }
    }

    if (!context_changed && (pad->pressed & STRONGHOLD_PAD_RT) != 0u) {
        if (commands->mode == STRONGHOLD_CONTROL_SQUAD) {
            commands->order_mode = STRONGHOLD_SQUAD_ATTACK_CHASE;
            output->actions |= STRONGHOLD_ACTION_ATTACK_MODE;
            context_changed = true;
        } else if (commands->mode == STRONGHOLD_CONTROL_BUILD) {
            output->actions |= STRONGHOLD_ACTION_BUILD_ITEM_NEXT;
            context_changed = true;
        }
    }

    /* LT tap is committed on release. Vertical LS while held means fine zoom
       and consumes the tap; in SQUAD a clean tap toggles Patrol/Hold instead. */
    if ((pad->pressed & STRONGHOLD_PAD_LT) != 0u) {
        commands->lt_tracking = true;
        commands->lt_fine_used = false;
        commands->lt_down_frame = simulation_frame;
    }
    if (commands->lt_tracking &&
        ((pad->pressed & ~STRONGHOLD_PAD_LT) != 0u ||
         (pad->held & ~STRONGHOLD_PAD_LT) != 0u)) {
        /* Another gameplay button cancels the tap interpretation. B is
           handled earlier and has already returned from this frame. */
        commands->lt_fine_used = true;
    }
    if (commands->lt_tracking && (pad->held & STRONGHOLD_PAD_LT) != 0u) {
        /* Use LS-Y after the shared 12% radial deadzone, not raw stick noise. */
        const int16_t zoom_y = pad->zoom_axis_y_q1000;
        if (zoom_y != 0) {
            commands->lt_fine_used = true;
            output->actions |= STRONGHOLD_ACTION_ZOOM_FINE;
            output->zoom_axis_y = zoom_y;
        }
    }
    if (commands->lt_tracking &&
        (pad->released & STRONGHOLD_PAD_LT) != 0u) {
        const uint64_t held_frames = simulation_frame - commands->lt_down_frame;
        if (!context_changed && !commands->lt_fine_used &&
            held_frames <= STRONGHOLD_LT_TAP_MAX_FRAMES) {
            if (commands->mode == STRONGHOLD_CONTROL_SQUAD) {
                commands->order_mode =
                    commands->order_mode == STRONGHOLD_SQUAD_PATROL
                        ? STRONGHOLD_SQUAD_HOLD : STRONGHOLD_SQUAD_PATROL;
                output->actions |= STRONGHOLD_ACTION_ORDER_MODE_CHANGED;
            } else if (commands->mode == STRONGHOLD_CONTROL_IDLE ||
                       commands->mode == STRONGHOLD_CONTROL_BUILD ||
                       commands->mode == STRONGHOLD_CONTROL_TEMPLATE) {
                output->actions |= STRONGHOLD_ACTION_ZOOM_PRESET_CYCLE;
            }
        }
        commands->lt_tracking = false;
        commands->lt_fine_used = false;
    }

    /* A is ignored on the same frame as a context change to prevent blind commits. */
    if (!context_changed && (pad->pressed & STRONGHOLD_PAD_A) != 0u) {
        if (commands->mode == STRONGHOLD_CONTROL_TEMPLATE) {
            output->actions |= STRONGHOLD_ACTION_CONFIRM;
            enter_mode(commands, STRONGHOLD_CONTROL_BUILD, output);
        } else if (commands->mode == STRONGHOLD_CONTROL_IDLE ||
                   commands->mode == STRONGHOLD_CONTROL_BUILD ||
                   commands->mode == STRONGHOLD_CONTROL_SQUAD) {
            output->actions |= STRONGHOLD_ACTION_CONFIRM;
        }
    }

    publish_state(commands, output);
}
