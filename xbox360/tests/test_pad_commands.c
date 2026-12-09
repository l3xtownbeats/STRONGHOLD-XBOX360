#include "pad_commands.h"
#include <assert.h>
#include <stdio.h>
static void step(StrongholdPadCommands *c, StrongholdGamepadState *p,
    StrongholdGamepadSample *s, uint32_t frame, uint32_t units,
    StrongholdPadCommandOutput *out)
{
    stronghold_pad_commands_update(c, p, frame, units, s, out);
    p->pressed = 0u; p->released = 0u;
}
int main(void)
{
    StrongholdPadCommands c;
    StrongholdGamepadState p = {0};
    StrongholdGamepadSample s = {0};
    StrongholdPadCommandOutput out;
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_IDLE);
    p.pressed = STRONGHOLD_PAD_DPAD_DOWN; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 1u, 0u, &out);
    assert((out.actions & STRONGHOLD_ACTION_CATEGORY) && out.category == STRONGHOLD_BUILD_CATEGORY_FOOD);
    assert(out.context == STRONGHOLD_PAD_CONTEXT_BUILD);
    p.pressed = STRONGHOLD_PAD_X; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 2u, 0u, &out);
    assert((out.actions & STRONGHOLD_ACTION_TEMPLATE) && out.template_kind == STRONGHOLD_TEMPLATE_FARM);
    assert(out.context == STRONGHOLD_PAD_CONTEXT_TEMPLATE);
    stronghold_pad_commands_build_result(&c, false); assert(c.context == STRONGHOLD_PAD_CONTEXT_TEMPLATE);
    stronghold_pad_commands_build_result(&c, true); assert(c.context == STRONGHOLD_PAD_CONTEXT_BUILD);
    p.pressed = STRONGHOLD_PAD_A; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 3u, 0u, &out); assert(out.actions == STRONGHOLD_ACTION_CONFIRM);
    p.held = 0u; p.pressed = STRONGHOLD_PAD_A; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 4u, 0u, &out); assert(out.actions == STRONGHOLD_ACTION_CONFIRM);
    p.pressed = STRONGHOLD_PAD_Y; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 5u, 0u, &out);
    assert((out.actions & STRONGHOLD_ACTION_TOGGLE_MODE) && out.context == STRONGHOLD_PAD_CONTEXT_SQUAD);
    p.pressed = STRONGHOLD_PAD_LB; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 6u, 5u, &out);
    assert((out.actions & STRONGHOLD_ACTION_GROUP_NEXT) && out.selected_group == 2u);
    p.pressed = STRONGHOLD_PAD_DPAD_LEFT; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 7u, 5u, &out);
    assert((out.actions & STRONGHOLD_ACTION_SQUAD_TYPE) && out.squad_type_slot == 4u);
    s.left_trigger = 255u; step(&c, &p, &s, 8u, 5u, &out);
    s.right_y = -12000;
    assert(stronghold_pad_commands_will_consume_right_y(&c, 17u, &s));
    s.right_y = 0; s.left_trigger = 0u; step(&c, &p, &s, 10u, 5u, &out);
    assert(out.actions & STRONGHOLD_ACTION_PATROL_HOLD);
    assert(out.patrol_mode && !out.attack_mode);
    p.pressed = STRONGHOLD_PAD_RT; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 11u, 5u, &out); assert(out.actions & STRONGHOLD_ACTION_ATTACK);
    assert(out.attack_mode && !out.patrol_mode);
    p.pressed = STRONGHOLD_PAD_Y; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 12u, 5u, &out); assert(out.context == STRONGHOLD_PAD_CONTEXT_BUILD);
    assert(!out.patrol_mode && !out.attack_mode);
    p.held = STRONGHOLD_PAD_RB; step(&c, &p, &s, 13u, 5u, &out);
    assert(out.camera_boost && !(out.actions & STRONGHOLD_ACTION_GROUP_PREV));
    p.pressed = STRONGHOLD_PAD_RT; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 14u, 0u, &out); assert(out.actions & STRONGHOLD_ACTION_NEXT_BUILDING);
    const uint8_t group_before = c.selected_group;
    /* In SQUAD, LB/RB are group commands and a simultaneous A is rejected. */
    c.context = STRONGHOLD_PAD_CONTEXT_SQUAD;
    p.pressed = STRONGHOLD_PAD_LB | STRONGHOLD_PAD_RB | STRONGHOLD_PAD_A;
    p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 15u, 5u, &out);
    assert(c.selected_group == group_before);
    assert(!(out.actions & STRONGHOLD_ACTION_CONFIRM));
    p.pressed = STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_RIGHT | STRONGHOLD_PAD_A;
    p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 16u, 5u, &out);
    assert(!(out.actions & STRONGHOLD_ACTION_SQUAD_TYPE));
    assert(!(out.actions & STRONGHOLD_ACTION_CONFIRM));
    c.context = STRONGHOLD_PAD_CONTEXT_BUILD;
    p.pressed = STRONGHOLD_PAD_BACK; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 17u, 0u, &out);
    assert(out.context == STRONGHOLD_PAD_CONTEXT_PAUSE && (out.actions & STRONGHOLD_ACTION_OPEN_PAUSE));
    p.pressed = STRONGHOLD_PAD_A; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 18u, 0u, &out); assert(out.actions & STRONGHOLD_ACTION_CONFIRM);
    p.pressed = STRONGHOLD_PAD_B; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 19u, 0u, &out); assert(out.actions & STRONGHOLD_ACTION_RESUME); assert(out.context == STRONGHOLD_PAD_CONTEXT_BUILD);
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_BUILD); p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_B; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 20u, 0u, &out); assert((out.actions & STRONGHOLD_ACTION_CANCEL) && !(out.actions & STRONGHOLD_ACTION_RESET));
    p.pressed = STRONGHOLD_PAD_B; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 25u, 0u, &out); assert((out.actions & STRONGHOLD_ACTION_RESET) && out.context == STRONGHOLD_PAD_CONTEXT_IDLE);
    /* RS movement above its 12% deadzone must invalidate a pending double-B. */
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_BUILD);
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_B; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 26u, 0u, &out);
    p.pressed = STRONGHOLD_PAD_B; p.held = p.pressed; p.buffered_pressed = p.pressed;
    s.right_x = 4500;
    step(&c, &p, &s, 29u, 0u, &out);
    assert((out.actions & STRONGHOLD_ACTION_CANCEL) &&
           !(out.actions & STRONGHOLD_ACTION_RESET));
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_BUILD);
    p = (StrongholdGamepadState){0}; s = (StrongholdGamepadSample){0};
    p.pressed = STRONGHOLD_PAD_DPAD_UP | STRONGHOLD_PAD_DPAD_LEFT | STRONGHOLD_PAD_A;
    p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 28u, 0u, &out);
    assert(!(out.actions & STRONGHOLD_ACTION_CATEGORY) && !(out.actions & STRONGHOLD_ACTION_CONFIRM));
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_BUILD); p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_B | STRONGHOLD_PAD_X; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 30u, 0u, &out); assert((out.actions & STRONGHOLD_ACTION_CANCEL) && !c.b_pending);
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_IDLE); p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_START; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 40u, 0u, &out);
    assert(out.context == STRONGHOLD_PAD_CONTEXT_SETTINGS && (out.actions & STRONGHOLD_ACTION_OPEN_SETTINGS));
    p.pressed = STRONGHOLD_PAD_START; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 41u, 0u, &out);
    assert(out.context == STRONGHOLD_PAD_CONTEXT_IDLE && (out.actions & STRONGHOLD_ACTION_APPLY_SETTINGS));
    /* LT gestures cannot leak across pause, even if released inside or after resume. */
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_BUILD);
    p = (StrongholdGamepadState){0}; s = (StrongholdGamepadSample){0};
    s.left_trigger = 255u;
    step(&c, &p, &s, 60u, 0u, &out);
    p.pressed = STRONGHOLD_PAD_BACK; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 61u, 0u, &out);
    assert(out.context == STRONGHOLD_PAD_CONTEXT_PAUSE && c.lt_suppressed_until_release);
    p.pressed = 0u; p.held = 0u; p.released = STRONGHOLD_PAD_BACK;
    s.left_trigger = 0u;
    step(&c, &p, &s, 62u, 0u, &out);
    assert(!(out.actions & STRONGHOLD_ACTION_ZOOM_CYCLE));
    p.pressed = STRONGHOLD_PAD_B; p.held = p.pressed; p.buffered_pressed = p.pressed; p.released = 0u;
    step(&c, &p, &s, 63u, 0u, &out);
    assert(out.context == STRONGHOLD_PAD_CONTEXT_BUILD);
    assert(!(out.actions & STRONGHOLD_ACTION_ZOOM_CYCLE));

    s.left_trigger = 255u;
    step(&c, &p, &s, 64u, 0u, &out);
    p.pressed = STRONGHOLD_PAD_BACK; p.held = p.pressed; p.buffered_pressed = p.pressed; p.released = 0u;
    step(&c, &p, &s, 65u, 0u, &out);
    assert(out.context == STRONGHOLD_PAD_CONTEXT_PAUSE && c.lt_suppressed_until_release);
    p.pressed = STRONGHOLD_PAD_B; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 66u, 0u, &out);
    assert(out.context == STRONGHOLD_PAD_CONTEXT_BUILD && c.lt_suppressed_until_release);
    s.right_y = -12000;
    assert(!stronghold_pad_commands_will_consume_right_y(&c, 74u, &s));
    s.right_y = 0;
    p.pressed = 0u; p.held = 0u; p.released = STRONGHOLD_PAD_B;
    s.left_trigger = 0u;
    step(&c, &p, &s, 75u, 0u, &out);
    assert(!(out.actions & STRONGHOLD_ACTION_ZOOM_CYCLE));
    assert(!c.lt_suppressed_until_release);

    /* Menu navigation and confirmation must be separate presses. */
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_MENU);
    p = (StrongholdGamepadState){0};
    p.pressed = STRONGHOLD_PAD_DPAD_DOWN | STRONGHOLD_PAD_A;
    p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 80u, 0u, &out);
    assert(out.actions & STRONGHOLD_ACTION_MENU_DOWN);
    assert(!(out.actions & STRONGHOLD_ACTION_CONFIRM));
    p.pressed = STRONGHOLD_PAD_A; p.held = p.pressed; p.buffered_pressed = p.pressed;
    step(&c, &p, &s, 81u, 0u, &out);
    assert(out.actions & STRONGHOLD_ACTION_CONFIRM);

    /* Both shoulder buttons boost camera only in camera/build contexts. */
    stronghold_pad_commands_init(&c, STRONGHOLD_PAD_CONTEXT_BUILD);
    s = (StrongholdGamepadSample){0};
    s.buttons = STRONGHOLD_PAD_LB;
    assert(stronghold_pad_commands_camera_boost(&c, &s));
    s.buttons = STRONGHOLD_PAD_RB;
    assert(stronghold_pad_commands_camera_boost(&c, &s));
    s.buttons = STRONGHOLD_PAD_LB | STRONGHOLD_PAD_RB;
    assert(stronghold_pad_commands_camera_boost(&c, &s));
    s.buttons = STRONGHOLD_PAD_RB | STRONGHOLD_PAD_A;
    assert(!stronghold_pad_commands_camera_boost(&c, &s));
    s.buttons = STRONGHOLD_PAD_RB | STRONGHOLD_PAD_DPAD_UP;
    assert(!stronghold_pad_commands_camera_boost(&c, &s));
    s.buttons = STRONGHOLD_PAD_RB;
    c.context = STRONGHOLD_PAD_CONTEXT_SQUAD;
    assert(!stronghold_pad_commands_camera_boost(&c, &s));
    c.context = STRONGHOLD_PAD_CONTEXT_MENU;
    assert(!stronghold_pad_commands_camera_boost(&c, &s));
    c.context = STRONGHOLD_PAD_CONTEXT_PAUSE;
    assert(!stronghold_pad_commands_camera_boost(&c, &s));
    c.context = STRONGHOLD_PAD_CONTEXT_SETTINGS;
    assert(!stronghold_pad_commands_camera_boost(&c, &s));
    puts("PASS: contextual Stronghold pad routing, menu, squads, zoom, template, cancel and LB/RB boost");
    return 0;
}
