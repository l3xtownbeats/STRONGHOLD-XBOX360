#include "rts_input.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>

static StrongholdRtsInputOutput tick(StrongholdRtsInputState *s,
                                     StrongholdRtsPadSample p)
{
    StrongholdRtsInputOutput o;
    stronghold_rts_input_update(s, &p, 16667u, 1000 * 65536,
                                512 * 65536, &o);
    return o;
}

static void test_state_machine_priority(void)
{
    StrongholdRtsInputState s;
    stronghold_rts_input_init(&s, 0, 0, 200 * 32 * 65536, 200 * 32 * 65536);

    StrongholdRtsPadSample p = {
        .buttons = STRONGHOLD_RTS_BUTTON_B |
                   STRONGHOLD_RTS_BUTTON_A |
                   STRONGHOLD_RTS_BUTTON_DOWN
    };
    StrongholdRtsInputOutput o = tick(&s, p);
    assert(s.mode == STRONGHOLD_RTS_IDLE);
    assert(o.actions == STRONGHOLD_RTS_ACT_CANCEL);
    assert((o.actions & STRONGHOLD_RTS_ACT_CONFIRM) == 0u);
    assert(s.category == STRONGHOLD_RTS_DEFENCE);

    (void)tick(&s, (StrongholdRtsPadSample){0});
    p = (StrongholdRtsPadSample){
        .buttons = STRONGHOLD_RTS_BUTTON_Y |
                   STRONGHOLD_RTS_BUTTON_A |
                   STRONGHOLD_RTS_BUTTON_DOWN
    };
    o = tick(&s, p);
    assert(s.mode == STRONGHOLD_RTS_BUILD);
    assert(o.actions == STRONGHOLD_RTS_ACT_MODE_CHANGED);
    assert(s.category == STRONGHOLD_RTS_DEFENCE);

    (void)tick(&s, (StrongholdRtsPadSample){0});
    p = (StrongholdRtsPadSample){
        .buttons = STRONGHOLD_RTS_BUTTON_DOWN |
                   STRONGHOLD_RTS_BUTTON_A
    };
    o = tick(&s, p);
    assert(s.category == STRONGHOLD_RTS_FOOD);
    assert((o.actions & STRONGHOLD_RTS_ACT_CATEGORY_CHANGED) != 0u);
    assert((o.actions & STRONGHOLD_RTS_ACT_CONFIRM) == 0u);

    (void)tick(&s, (StrongholdRtsPadSample){0});
    p = (StrongholdRtsPadSample){.buttons = STRONGHOLD_RTS_BUTTON_Y};
    o = tick(&s, p);
    assert(s.mode == STRONGHOLD_RTS_COMMAND);
    (void)tick(&s, (StrongholdRtsPadSample){0});

    p = (StrongholdRtsPadSample){
        .buttons = STRONGHOLD_RTS_BUTTON_RIGHT |
                   STRONGHOLD_RTS_BUTTON_A
    };
    o = tick(&s, p);
    assert(s.category == STRONGHOLD_RTS_FOOD);
    assert((o.actions & STRONGHOLD_RTS_ACT_CATEGORY_CHANGED) == 0u);
    assert((o.actions & STRONGHOLD_RTS_ACT_CONFIRM) == 0u);

    (void)tick(&s, (StrongholdRtsPadSample){0});
    p = (StrongholdRtsPadSample){
        .buttons = STRONGHOLD_RTS_BUTTON_LB |
                   STRONGHOLD_RTS_BUTTON_A
    };
    o = tick(&s, p);
    assert(s.selected_group == 1u);
    assert((o.actions & STRONGHOLD_RTS_ACT_GROUP_CHANGED) != 0u);
    assert((o.actions & STRONGHOLD_RTS_ACT_CONFIRM) == 0u);

    (void)tick(&s, (StrongholdRtsPadSample){0});
    p = (StrongholdRtsPadSample){
        .buttons = STRONGHOLD_RTS_BUTTON_A,
        .left_trigger = 255u,
        .right_trigger = 255u
    };
    o = tick(&s, p);
    assert((o.actions & STRONGHOLD_RTS_ACT_CONFIRM) != 0u);
    assert(o.confirm_order_mode == STRONGHOLD_RTS_ORDER_ATTACK_CHASE);

    (void)tick(&s, (StrongholdRtsPadSample){0});
    p = (StrongholdRtsPadSample){
        .buttons = STRONGHOLD_RTS_BUTTON_BACK |
                   STRONGHOLD_RTS_BUTTON_A
    };
    o = tick(&s, p);
    assert(o.actions == STRONGHOLD_RTS_ACT_PAUSE_MENU);

    (void)tick(&s, (StrongholdRtsPadSample){0});
    p = (StrongholdRtsPadSample){
        .buttons = STRONGHOLD_RTS_BUTTON_START |
                   STRONGHOLD_RTS_BUTTON_DOWN
    };
    o = tick(&s, p);
    assert(o.actions == STRONGHOLD_RTS_ACT_QUICK_SETTINGS);
}

static void test_menu_context_consumes_edges(void)
{
    StrongholdRtsInputState s;
    stronghold_rts_input_init(&s, 0, 0, 0, 0);
    StrongholdRtsPadSample p = {
        .buttons = STRONGHOLD_RTS_BUTTON_Y |
                   STRONGHOLD_RTS_BUTTON_DOWN
    };
    StrongholdRtsInputOutput o;
    stronghold_rts_input_update_context(
        &s, &p, 16667u, 1000 * 65536, 512 * 65536, false, &o);
    assert(o.actions == 0u && o.pressed == 0u);
    assert(s.mode == STRONGHOLD_RTS_IDLE);
    assert(s.category == STRONGHOLD_RTS_DEFENCE);

    /* A held menu button does not become a new gameplay press on resume. */
    stronghold_rts_input_update_context(
        &s, &p, 16667u, 1000 * 65536, 512 * 65536, true, &o);
    assert(o.actions == 0u && o.pressed == 0u);
    assert(s.mode == STRONGHOLD_RTS_IDLE);

    p = (StrongholdRtsPadSample){0};
    stronghold_rts_input_update_context(
        &s, &p, 16667u, 1000 * 65536, 512 * 65536, true, &o);
    p.buttons = STRONGHOLD_RTS_BUTTON_Y;
    stronghold_rts_input_update_context(
        &s, &p, 16667u, 1000 * 65536, 512 * 65536, true, &o);
    assert(s.mode == STRONGHOLD_RTS_BUILD);
    assert(o.actions == STRONGHOLD_RTS_ACT_MODE_CHANGED);
}

int main(void)
{
    test_state_machine_priority();
    test_menu_context_consumes_edges();

    StrongholdRtsInputState s;
    stronghold_rts_input_init(&s, 0, 0, 33 * 65536, 65 * 65536);
    assert(s.mode == STRONGHOLD_RTS_IDLE);
    assert(s.focus_x_fp == 32 * 65536);
    assert(s.focus_y_fp == 64 * 65536);

    StrongholdRtsPadSample p = {0};
    p.left_x = 32767;
    p.right_x = 32767;
    StrongholdRtsInputOutput o = tick(&s, p);
    assert(o.camera_dx_fp > 0);
    assert(!o.focus_active);
    assert(o.focus_dx_fp == 0);

    p = (StrongholdRtsPadSample){ .buttons = STRONGHOLD_RTS_BUTTON_Y };
    o = tick(&s, p);
    assert(s.mode == STRONGHOLD_RTS_BUILD);
    assert((o.actions & STRONGHOLD_RTS_ACT_MODE_CHANGED) != 0u);
    /* The mode-transition frame is consumed; focus updates on the next tick. */
    assert(!o.focus_active);

    p = (StrongholdRtsPadSample){ .right_x = 32767 };
    o = tick(&s, p);
    assert(o.focus_dx_fp > 0);
    assert((s.focus_x_fp % (32 * 65536)) == 0);

    p = (StrongholdRtsPadSample){ .buttons = STRONGHOLD_RTS_BUTTON_DOWN };
    o = tick(&s, p);
    assert(s.category == STRONGHOLD_RTS_FOOD);
    assert((o.actions & STRONGHOLD_RTS_ACT_CATEGORY_CHANGED) != 0u);

    p = (StrongholdRtsPadSample){ .buttons = STRONGHOLD_RTS_BUTTON_X };
    o = tick(&s, p);
    assert(o.auto_template == STRONGHOLD_RTS_TEMPLATE_FARM);
    assert((o.actions & STRONGHOLD_RTS_ACT_AUTO_TEMPLATE) != 0u);

    p = (StrongholdRtsPadSample){ .buttons = STRONGHOLD_RTS_BUTTON_Y };
    o = tick(&s, p);
    assert(s.mode == STRONGHOLD_RTS_COMMAND);

    p = (StrongholdRtsPadSample){ .buttons = STRONGHOLD_RTS_BUTTON_LB };
    o = tick(&s, p);
    assert(s.selected_group == 1u);
    assert((o.actions & STRONGHOLD_RTS_ACT_GROUP_CHANGED) != 0u);

    p = (StrongholdRtsPadSample){ .buttons = STRONGHOLD_RTS_BUTTON_RB };
    o = tick(&s, p);
    assert(s.selected_group == 0u);

    p = (StrongholdRtsPadSample){ .left_trigger = 255u };
    o = tick(&s, p);
    assert(s.order_mode == STRONGHOLD_RTS_ORDER_NONE);
    assert((o.actions & STRONGHOLD_RTS_ACT_ORDER_CHANGED) == 0u);

    p = (StrongholdRtsPadSample){
        .buttons = STRONGHOLD_RTS_BUTTON_A, .left_trigger = 255u
    };
    o = tick(&s, p);
    assert(o.confirm_order_mode == STRONGHOLD_RTS_ORDER_PATROL_HOLD);
    assert(s.order_mode == STRONGHOLD_RTS_ORDER_PATROL_HOLD);
    assert((o.actions & STRONGHOLD_RTS_ACT_CONFIRM) != 0u);

    p = (StrongholdRtsPadSample){0};
    (void)tick(&s, p);
    p = (StrongholdRtsPadSample){
        .buttons = STRONGHOLD_RTS_BUTTON_A, .right_trigger = 255u
    };
    o = tick(&s, p);
    assert(o.confirm_order_mode == STRONGHOLD_RTS_ORDER_ATTACK_CHASE);
    assert(s.order_mode == STRONGHOLD_RTS_ORDER_ATTACK_CHASE);

    p = (StrongholdRtsPadSample){ .buttons = STRONGHOLD_RTS_BUTTON_B };
    o = tick(&s, p);
    assert(s.mode == STRONGHOLD_RTS_IDLE);
    assert((o.actions & STRONGHOLD_RTS_ACT_CANCEL) != 0u);
    assert(!o.focus_active);

    p = (StrongholdRtsPadSample){ .buttons = STRONGHOLD_RTS_BUTTON_BACK };
    o = tick(&s, p);
    assert((o.actions & STRONGHOLD_RTS_ACT_PAUSE_MENU) != 0u);

    p = (StrongholdRtsPadSample){ .buttons = STRONGHOLD_RTS_BUTTON_START };
    o = tick(&s, p);
    assert((o.actions & STRONGHOLD_RTS_ACT_QUICK_SETTINGS) != 0u);

    stronghold_rts_input_init(&s, 0, 0, INT32_MAX, INT32_MIN);
    assert(s.focus_x_fp == 1023 * 32 * 65536);
    assert(s.focus_y_fp == -1024 * 32 * 65536);
    assert((s.focus_x_fp % (32 * 65536)) == 0);
    assert((s.focus_y_fp % (32 * 65536)) == 0);

    puts("RTS controller state machine priority tests: PASS");
    return 0;
}
