#include "pad_commands.h"

#include <assert.h>
#include <stdio.h>

static void tick(
    StrongholdPadCommands *commands,
    StrongholdGamepadState *pad,
    StrongholdGamepadSample *sample,
    uint64_t frame,
    uint32_t pressed,
    uint32_t released,
    uint32_t held,
    StrongholdPadCommandOutput *out)
{
    pad->pressed = pressed;
    pad->released = released;
    pad->held = held;
    stronghold_pad_commands_update(commands, pad, frame, sample, out);
}

int main(void)
{
    StrongholdPadCommands commands;
    StrongholdGamepadState pad = {0};
    StrongholdGamepadSample sample = {0};
    StrongholdPadCommandOutput out;
    stronghold_pad_commands_init(&commands);

    /* D-pad selects category and enters BUILD; same-frame A is not confirmed. */
    tick(&commands, &pad, &sample, 1u,
         STRONGHOLD_PAD_DPAD_DOWN | STRONGHOLD_PAD_A, 0u,
         STRONGHOLD_PAD_DPAD_DOWN | STRONGHOLD_PAD_A, &out);
    assert((out.actions & STRONGHOLD_ACTION_CATEGORY_CHANGED) != 0u);
    assert((out.actions & STRONGHOLD_ACTION_CONFIRM) == 0u);
    assert(out.category == STRONGHOLD_BUILD_FOOD);
    assert(out.mode == STRONGHOLD_CONTROL_BUILD);

    /* X starts template placement; A confirms on a fresh frame. */
    tick(&commands, &pad, &sample, 2u, STRONGHOLD_PAD_X, 0u,
         STRONGHOLD_PAD_X, &out);
    assert((out.actions & STRONGHOLD_ACTION_AUTO_TEMPLATE) != 0u);
    assert(out.mode == STRONGHOLD_CONTROL_TEMPLATE);
    tick(&commands, &pad, &sample, 3u, 0u, STRONGHOLD_PAD_X, 0u, &out);
    tick(&commands, &pad, &sample, 4u, STRONGHOLD_PAD_A, 0u,
         STRONGHOLD_PAD_A, &out);
    assert((out.actions & STRONGHOLD_ACTION_CONFIRM) != 0u);
    assert(out.mode == STRONGHOLD_CONTROL_BUILD);

    /* Y toggles to squad; LB/RB cycle groups, RT selects attack/chase. */
    tick(&commands, &pad, &sample, 5u, STRONGHOLD_PAD_Y, 0u,
         STRONGHOLD_PAD_Y, &out);
    assert(out.mode == STRONGHOLD_CONTROL_SQUAD);
    tick(&commands, &pad, &sample, 6u, STRONGHOLD_PAD_LB, 0u,
         STRONGHOLD_PAD_LB, &out);
    assert((out.actions & STRONGHOLD_ACTION_NEXT_GROUP) != 0u);
    assert(out.squad_slot == 2u);
    tick(&commands, &pad, &sample, 7u, STRONGHOLD_PAD_RT, 0u,
         STRONGHOLD_PAD_RT, &out);
    assert((out.actions & STRONGHOLD_ACTION_ATTACK_MODE) != 0u);
    assert(out.order_mode == STRONGHOLD_SQUAD_ATTACK_CHASE);

    /* LT short tap toggles Patrol/Hold in SQUAD. */
    tick(&commands, &pad, &sample, 8u, STRONGHOLD_PAD_LT, 0u,
         STRONGHOLD_PAD_LT, &out);
    tick(&commands, &pad, &sample, 10u, 0u, STRONGHOLD_PAD_LT, 0u, &out);
    assert((out.actions & STRONGHOLD_ACTION_ORDER_MODE_CHANGED) != 0u);
    assert(out.order_mode == STRONGHOLD_SQUAD_PATROL);

    /* LS motion below the 12% deadzone must not consume the LT tap. */
    tick(&commands, &pad, &sample, 11u, STRONGHOLD_PAD_LT, 0u,
         STRONGHOLD_PAD_LT, &out);
    sample.left_y = 3000;
    pad.zoom_axis_y_q1000 = 0;
    tick(&commands, &pad, &sample, 12u, 0u, 0u,
         STRONGHOLD_PAD_LT, &out);
    assert((out.actions & STRONGHOLD_ACTION_ZOOM_FINE) == 0u);
    tick(&commands, &pad, &sample, 13u, 0u, STRONGHOLD_PAD_LT, 0u, &out);
    assert((out.actions & STRONGHOLD_ACTION_ORDER_MODE_CHANGED) != 0u);
    assert(out.order_mode == STRONGHOLD_SQUAD_HOLD);

    /* Normalized LS-Y crosses the deadzone; it consumes the LT tap. */
    tick(&commands, &pad, &sample, 14u, STRONGHOLD_PAD_LT, 0u,
         STRONGHOLD_PAD_LT, &out);
    sample.left_y = 9000;
    pad.zoom_axis_y_q1000 = 250;
    tick(&commands, &pad, &sample, 15u, 0u, 0u,
         STRONGHOLD_PAD_LT, &out);
    assert((out.actions & STRONGHOLD_ACTION_ZOOM_FINE) != 0u);
    assert(out.zoom_axis_y == 250);
    sample.left_y = 0;
    pad.zoom_axis_y_q1000 = 0;
    tick(&commands, &pad, &sample, 16u, 0u, STRONGHOLD_PAD_LT, 0u, &out);
    assert((out.actions & STRONGHOLD_ACTION_ORDER_MODE_CHANGED) == 0u);

    /* Y returns to BUILD. RT cycles catalogue, then A confirms separately. */
    tick(&commands, &pad, &sample, 17u, STRONGHOLD_PAD_Y, 0u,
         STRONGHOLD_PAD_Y, &out);
    assert(out.mode == STRONGHOLD_CONTROL_BUILD);
    tick(&commands, &pad, &sample, 18u, STRONGHOLD_PAD_RT, 0u,
         STRONGHOLD_PAD_RT, &out);
    assert((out.actions & STRONGHOLD_ACTION_BUILD_ITEM_NEXT) != 0u);
    tick(&commands, &pad, &sample, 19u, STRONGHOLD_PAD_A, 0u,
         STRONGHOLD_PAD_A, &out);
    assert((out.actions & STRONGHOLD_ACTION_CONFIRM) != 0u);

    /* Clean B double-tap resets; an intervening input invalidates the pair. */
    tick(&commands, &pad, &sample, 20u, STRONGHOLD_PAD_B, 0u,
         STRONGHOLD_PAD_B, &out);
    assert((out.actions & STRONGHOLD_ACTION_CANCEL) != 0u);
    tick(&commands, &pad, &sample, 21u, 0u, STRONGHOLD_PAD_B, 0u, &out);
    tick(&commands, &pad, &sample, 23u, STRONGHOLD_PAD_B, 0u,
         STRONGHOLD_PAD_B, &out);
    assert((out.actions & STRONGHOLD_ACTION_QUICK_CANCEL) != 0u);
    assert(out.mode == STRONGHOLD_CONTROL_IDLE);

    tick(&commands, &pad, &sample, 24u, STRONGHOLD_PAD_B, 0u,
         STRONGHOLD_PAD_B, &out);
    tick(&commands, &pad, &sample, 25u, 0u, STRONGHOLD_PAD_B, 0u, &out);
    tick(&commands, &pad, &sample, 26u, STRONGHOLD_PAD_X, 0u,
         STRONGHOLD_PAD_X, &out);
    tick(&commands, &pad, &sample, 27u, 0u, STRONGHOLD_PAD_X, 0u, &out);
    tick(&commands, &pad, &sample, 28u, STRONGHOLD_PAD_B, 0u,
         STRONGHOLD_PAD_B, &out);
    assert((out.actions & STRONGHOLD_ACTION_QUICK_CANCEL) == 0u);

    /* Menu owns navigation: Up+A navigates only; A on a fresh frame confirms. */
    stronghold_pad_commands_set_mode(&commands, STRONGHOLD_CONTROL_MENU);
    tick(&commands, &pad, &sample, 29u,
         STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_A, 0u,
         STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_A, &out);
    assert((out.actions & STRONGHOLD_ACTION_MENU_NAVIGATE) != 0u);
    assert((out.actions & STRONGHOLD_ACTION_MENU_CONFIRM) == 0u);
    tick(&commands, &pad, &sample, 30u, 0u,
         STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_A, 0u, &out);
    tick(&commands, &pad, &sample, 31u, STRONGHOLD_PAD_A, 0u,
         STRONGHOLD_PAD_A, &out);
    assert((out.actions & STRONGHOLD_ACTION_MENU_CONFIRM) != 0u);
    tick(&commands, &pad, &sample, 32u, STRONGHOLD_PAD_BACK, 0u,
         STRONGHOLD_PAD_BACK, &out);
    assert((out.actions & STRONGHOLD_ACTION_MENU_ROOT) != 0u);
    tick(&commands, &pad, &sample, 33u, STRONGHOLD_PAD_START, 0u,
         STRONGHOLD_PAD_START, &out);
    assert((out.actions & STRONGHOLD_ACTION_MENU_APPLY) != 0u);

    /* A diagonal D-pad edge consumes the menu frame; it cannot confirm. */
    tick(&commands, &pad, &sample, 34u,
         STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_RIGHT |
             STRONGHOLD_PAD_A, 0u,
         STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_RIGHT |
             STRONGHOLD_PAD_A, &out);
    assert((out.actions & STRONGHOLD_ACTION_MENU_NAVIGATE) != 0u);
    assert(out.menu_x == 1 && out.menu_y == -1);
    assert((out.actions & STRONGHOLD_ACTION_MENU_CONFIRM) == 0u);
    tick(&commands, &pad, &sample, 35u, STRONGHOLD_PAD_LB, 0u,
         STRONGHOLD_PAD_LB, &out);
    assert((out.actions & STRONGHOLD_ACTION_MENU_PREVIOUS_PAGE) != 0u);
    tick(&commands, &pad, &sample, 36u, STRONGHOLD_PAD_RB, 0u,
         STRONGHOLD_PAD_RB, &out);
    assert((out.actions & STRONGHOLD_ACTION_MENU_NEXT_PAGE) != 0u);

    /* IDLE retains the global A=confirm contract. */
    stronghold_pad_commands_set_mode(&commands, STRONGHOLD_CONTROL_IDLE);
    tick(&commands, &pad, &sample, 37u, STRONGHOLD_PAD_A, 0u,
         STRONGHOLD_PAD_A, &out);
    assert((out.actions & STRONGHOLD_ACTION_CONFIRM) != 0u);

    /* A diagonal 6%+6% stick deflection exceeds the 8% radial threshold. */
    stronghold_pad_commands_set_mode(&commands, STRONGHOLD_CONTROL_IDLE);
    sample.right_x = 1966;
    sample.right_y = 1966;
    tick(&commands, &pad, &sample, 38u, STRONGHOLD_PAD_B, 0u,
         STRONGHOLD_PAD_B, &out);
    tick(&commands, &pad, &sample, 39u, 0u, STRONGHOLD_PAD_B, 0u, &out);
    sample.right_x = 0;
    sample.right_y = 0;
    tick(&commands, &pad, &sample, 40u, STRONGHOLD_PAD_B, 0u,
         STRONGHOLD_PAD_B, &out);
    assert((out.actions & STRONGHOLD_ACTION_QUICK_CANCEL) == 0u);

    puts("PASS: contextual categories, template, squads, LT/RT, quick-cancel, menu isolation");
    return 0;
}
