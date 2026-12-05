#include "sh_radial_menu.h"

#include <stddef.h>
#include <string.h>

#define SH_RADIAL_INITIAL_REPEAT_FRAMES 12u
#define SH_RADIAL_REPEAT_FRAMES 5u

static int8_t navigation_direction(int16_t left_x)
{
    if (left_x > SH_RADIAL_STICK_DEADZONE_RAW)
        return 1;
    if (left_x < -SH_RADIAL_STICK_DEADZONE_RAW)
        return -1;
    return 0;
}

static void move_selection(sh_radial_state_t *state, int8_t direction)
{
    if (direction > 0) {
        state->selected_index =
            (uint8_t)((state->selected_index + 1u) % SH_BUILD_ITEM_COUNT);
    } else if (direction < 0) {
        state->selected_index = state->selected_index == 0u
            ? (uint8_t)(SH_BUILD_ITEM_COUNT - 1u)
            : (uint8_t)(state->selected_index - 1u);
    }
}

static void fill_output(
    const sh_radial_state_t *state,
    sh_radial_output_t *output)
{
    output->active = state->active;
    output->selected_index = state->selected_index;
    output->selected_item = state->items[state->selected_index];
}

void sh_radial_init(sh_radial_state_t *state)
{
    if (state == NULL)
        return;

    memset(state, 0, sizeof(*state));
    state->items[0] = SH_BUILD_BARRACKS;
    state->items[1] = SH_BUILD_ARCHERS;
    state->items[2] = SH_BUILD_FARM;
    state->items[3] = SH_BUILD_WALL;
    state->pending_item = SH_BUILD_BARRACKS;
}

void sh_radial_update(
    sh_radial_state_t *state,
    const StrongholdGamepadState *pad,
    const StrongholdGamepadSample *sample,
    sh_radial_output_t *output)
{
    if (output == NULL)
        return;

    memset(output, 0, sizeof(*output));
    if (state == NULL || pad == NULL || sample == NULL ||
        state->selected_index >= SH_BUILD_ITEM_COUNT)
        return;

    /* Y is an edge-triggered toggle; holding it cannot reopen the menu. */
    if ((pad->pressed & STRONGHOLD_PAD_Y) != 0u) {
        if (state->active) {
            state->active = false;
            state->navigation_direction = 0;
            state->navigation_repeat_countdown = 0u;
            output->closed = true;
        } else {
            state->active = true;
            state->selected_index = 0u;
            state->navigation_direction = 0;
            state->navigation_repeat_countdown = 0u;
            output->opened = true;
        }
        fill_output(state, output);
        return;
    }

    if (!state->active) {
        fill_output(state, output);
        return;
    }

    /* B wins over A if both edges arrive in the same frame. */
    if ((pad->pressed & STRONGHOLD_PAD_B) != 0u) {
        state->active = false;
        state->navigation_direction = 0;
        state->navigation_repeat_countdown = 0u;
        output->closed = true;
        output->cancelled = true;
        fill_output(state, output);
        return;
    }

    if ((pad->pressed & STRONGHOLD_PAD_A) != 0u) {
        state->pending_item = state->items[state->selected_index];
        state->pending_confirmation = true;
        state->active = false;
        state->navigation_direction = 0;
        state->navigation_repeat_countdown = 0u;
        output->closed = true;
        output->confirmed = true;
        fill_output(state, output);
        return;
    }

    /*
     * One immediate step on entering the deadzone direction, then delayed
     * repeats while held. Releasing to the deadzone re-arms the next step.
     */
    {
        const int8_t direction = navigation_direction(sample->left_x);

        if (direction == 0) {
            state->navigation_direction = 0;
            state->navigation_repeat_countdown = 0u;
        } else if (direction != state->navigation_direction) {
            state->navigation_direction = direction;
            state->navigation_repeat_countdown =
                SH_RADIAL_INITIAL_REPEAT_FRAMES;
            move_selection(state, direction);
        } else if (state->navigation_repeat_countdown > 0u) {
            --state->navigation_repeat_countdown;
        } else {
            move_selection(state, direction);
            state->navigation_repeat_countdown = SH_RADIAL_REPEAT_FRAMES;
        }
    }

    fill_output(state, output);
}

bool sh_radial_is_active(const sh_radial_state_t *state)
{
    return state != NULL && state->active;
}

int8_t sh_radial_get_selected_index(const sh_radial_state_t *state)
{
    if (state == NULL || state->selected_index >= SH_BUILD_ITEM_COUNT)
        return -1;
    return (int8_t)state->selected_index;
}

sh_build_type_t sh_radial_get_selected_item(const sh_radial_state_t *state)
{
    if (state == NULL || state->selected_index >= SH_BUILD_ITEM_COUNT)
        return SH_BUILD_BARRACKS;
    return state->items[state->selected_index];
}

bool sh_radial_take_confirmed(
    sh_radial_state_t *state,
    sh_build_type_t *selected_item)
{
    if (state == NULL || selected_item == NULL ||
        !state->pending_confirmation)
        return false;

    *selected_item = state->pending_item;
    state->pending_confirmation = false;
    return true;
}
