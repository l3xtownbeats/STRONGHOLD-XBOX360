#include "pad_commands.h"
#include <assert.h>
#include <stdio.h>

static void step(StrongholdPadCommands *c, StrongholdGamepadState *p,
    StrongholdGamepadSample *s, uint32_t frame, StrongholdPadCommandOutput *out)
{
    stronghold_pad_commands_update(c, p, frame, 0u, s, out);
    p->pressed = 0u;
    p->released = 0u;
    p->buffered_pressed = 0u;
}

int main(void)
{
    StrongholdPadCommands c;
    StrongholdGamepadState p = {0};
    StrongholdGamepadSample s = {0};
    StrongholdPadCommandOutput out;

    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_IDLE);

    /* A/X are native mouse buttons only; no legacy template or mode switch. */
    p.pressed = STRONGHOLD_PAD_A | STRONGHOLD_PAD_X;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 1u, &out);
    assert(out.actions == 0u);

    /* B is one-step cancel. A second press never resets the controller state. */
    p.pressed = STRONGHOLD_PAD_B;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 2u, &out);
    assert(out.actions == STRONGHOLD_ACTION_CANCEL);
    p.pressed = STRONGHOLD_PAD_B;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 3u, &out);
    assert(out.actions == STRONGHOLD_ACTION_CANCEL);
    assert((out.actions & STRONGHOLD_ACTION_RESET) == 0u);

    /* Y is always Stop, never a build/squad mode toggle. */
    p.pressed = STRONGHOLD_PAD_Y;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 4u, &out);
    assert(out.actions & STRONGHOLD_ACTION_STOP);
    assert((out.actions & STRONGHOLD_ACTION_TOGGLE_MODE) == 0u);

    /* LB/RB step backwards/forwards through all ten saved groups. */
    p.pressed = STRONGHOLD_PAD_LB;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 5u, &out);
    assert((out.actions & STRONGHOLD_ACTION_GROUP_PREV) && out.selected_group == 10u);
    p.pressed = STRONGHOLD_PAD_RB;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 6u, &out);
    assert((out.actions & STRONGHOLD_ACTION_GROUP_NEXT) && out.selected_group == 1u);

    /* Category navigation uses the same shoulders while the build panel is active. */
    stronghold_pad_commands_set_context(&c, STRONGHOLD_PAD_CONTEXT_BUILD);
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_RB;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 7u, &out);
    assert((out.actions & STRONGHOLD_ACTION_CATEGORY) != 0u);
    assert(out.category == STRONGHOLD_BUILD_CATEGORY_DEFENSE);
    p.pressed = STRONGHOLD_PAD_RB;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 8u, &out);
    assert(out.category == STRONGHOLD_BUILD_CATEGORY_FOOD);
    stronghold_pad_commands_set_context(&c, STRONGHOLD_PAD_CONTEXT_IDLE);

    /* D-pad tap recalls one of the four quick groups immediately. */
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_DPAD_RIGHT;
    p.held = STRONGHOLD_PAD_DPAD_RIGHT;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 10u, &out);
    assert((out.actions & STRONGHOLD_ACTION_GROUP_SELECT) && out.selected_group == 2u);

    /* LT + D-pad assigns without a hidden long-press timer. */
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_DPAD_DOWN;
    p.held = STRONGHOLD_PAD_DPAD_DOWN | STRONGHOLD_PAD_LT;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 20u, &out);
    assert((out.actions & STRONGHOLD_ACTION_GROUP_ASSIGN) && out.selected_group == 3u);
    assert((out.actions & STRONGHOLD_ACTION_GROUP_SELECT) == 0u);

    /* R3 recentres the camera. */
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_R3;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 40u, &out);
    assert(out.actions & STRONGHOLD_ACTION_CENTER_CAMERA);

    /* LT/RT provide smooth analog zoom, rate-limited to one native wheel notch. */
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_IDLE);
    p = (StrongholdGamepadState){0};
    s = (StrongholdGamepadSample){0};
    s.right_trigger = 255u;
    for (uint32_t frame = 1u; frame <= 15u; ++frame)
        step(&c, &p, &s, frame, &out);
    assert((out.actions & STRONGHOLD_ACTION_ZOOM_FINE) && out.zoom_axis_q1000 == 1000);

    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_IDLE);
    p = (StrongholdGamepadState){0};
    s = (StrongholdGamepadSample){0};
    s.left_trigger = 255u;
    for (uint32_t frame = 1u; frame <= 15u; ++frame)
        step(&c, &p, &s, frame, &out);
    assert((out.actions & STRONGHOLD_ACTION_ZOOM_FINE) && out.zoom_axis_q1000 == -1000);

    /* Analog zoom never consumes right-stick Y; both sticks remain independent. */
    s.right_y = -12000;
    assert(!stronghold_pad_commands_will_consume_right_y(&c, 16u, &s));

    /* Back opens map/objectives; B closes it. */
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_IDLE);
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_BACK;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 50u, &out);
    assert((out.actions & STRONGHOLD_ACTION_OPEN_MAP) &&
        out.context == STRONGHOLD_PAD_CONTEXT_MAP);
    p.pressed = STRONGHOLD_PAD_B;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 51u, &out);
    assert((out.actions & STRONGHOLD_ACTION_MENU_BACK) &&
        out.context == STRONGHOLD_PAD_CONTEXT_IDLE);

    /* Start pauses; B returns to the previous context. */
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_START;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 60u, &out);
    assert((out.actions & STRONGHOLD_ACTION_OPEN_PAUSE) &&
        out.context == STRONGHOLD_PAD_CONTEXT_PAUSE);
    p.pressed = STRONGHOLD_PAD_B;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 61u, &out);
    assert((out.actions & STRONGHOLD_ACTION_RESUME) &&
        out.context == STRONGHOLD_PAD_CONTEXT_IDLE);

    /* In menus, D-pad navigates; A confirms only on a separate press. */
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_MENU);
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_DPAD_DOWN | STRONGHOLD_PAD_A;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 70u, &out);
    assert(out.actions & STRONGHOLD_ACTION_MENU_DOWN);
    assert((out.actions & STRONGHOLD_ACTION_CONFIRM) == 0u);
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_RB;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 70u, &out);
    assert(out.actions & STRONGHOLD_ACTION_MENU_RIGHT);
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_A;
    p.held = p.pressed;
    p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 71u, &out);
    assert(out.actions & STRONGHOLD_ACTION_CONFIRM);

    puts("PASS: V8 mouse parity, stop/cancel, groups, analog zoom, map and pause");
    return 0;
}
