#include "native_gameplay_bridge.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    unsigned camera_calls, focus_calls, menu_calls, build_calls, squad_calls;
    unsigned center_calls, context_calls, cancel_calls, reset_calls;
    uint32_t last_menu, last_build, last_squad, last_context;
    int32_t camera_x, camera_y, cursor_x, cursor_y, center_x, center_y;
    bool fail_build;
} FakeHost;

static bool camera_tick(void *opaque, int32_t x, int32_t y,
    uint8_t zoom, int16_t fine, bool boost)
{
    FakeHost *f = opaque; (void)zoom; (void)fine; (void)boost;
    ++f->camera_calls; f->camera_x = x; f->camera_y = y; return true;
}
static bool focus_tick(void *opaque, int32_t x, int32_t y)
{
    FakeHost *f = opaque; ++f->focus_calls; f->cursor_x = x; f->cursor_y = y; return true;
}
static bool center_camera(void *opaque, int32_t x, int32_t y)
{
    FakeHost *f = opaque; ++f->center_calls; f->center_x = x; f->center_y = y; return true;
}
static bool menu_actions(void *opaque, uint32_t a)
{ FakeHost *f = opaque; ++f->menu_calls; f->last_menu = a; return true; }
static bool build_actions(void *opaque, uint32_t a, StrongholdBuildCategory c,
    StrongholdTemplateKind t)
{ FakeHost *f = opaque; (void)c; (void)t; ++f->build_calls; f->last_build = a; return !f->fail_build; }
static bool squad_actions(void *opaque, uint32_t a, uint8_t g, uint8_t s,
    bool p, bool attack)
{ FakeHost *f = opaque; (void)g; (void)s; (void)p; (void)attack; ++f->squad_calls; f->last_squad = a; return true; }
static bool context_actions(void *opaque, uint32_t a, StrongholdPadContext c)
{ FakeHost *f = opaque; (void)c; ++f->context_calls; f->last_context = a; return true; }
static bool cancel_action(void *opaque)
{ ++((FakeHost *)opaque)->cancel_calls; return true; }
static bool reset_action(void *opaque)
{ ++((FakeHost *)opaque)->reset_calls; return true; }

static StrongholdNativeGameplayHost full_host(FakeHost *f)
{
    StrongholdNativeGameplayHost h;
    memset(&h, 0, sizeof(h)); h.context = f;
    h.camera_tick = camera_tick; h.focus_tick = focus_tick;
    h.center_camera = center_camera;
    h.menu_actions = menu_actions; h.build_actions = build_actions;
    h.squad_actions = squad_actions; h.context_actions = context_actions;
    h.cancel = cancel_action; h.reset = reset_action;
    return h;
}

static void test_routes_intents_without_fabricating_engine_calls(void)
{
    StrongholdGamepadState pad; memset(&pad, 0, sizeof(pad));
    pad.camera_x_fp = 1234; pad.camera_y_fp = 2345;
    pad.cursor_x_fp = 3456; pad.cursor_y_fp = 4567;
    StrongholdPadCommandOutput out; memset(&out, 0, sizeof(out));
    out.context = STRONGHOLD_PAD_CONTEXT_BUILD;
    out.category = STRONGHOLD_BUILD_CATEGORY_FOOD;
    out.template_kind = STRONGHOLD_TEMPLATE_FARM;
    out.actions = STRONGHOLD_ACTION_CATEGORY | STRONGHOLD_ACTION_CONFIRM |
        STRONGHOLD_ACTION_OPEN_PAUSE | STRONGHOLD_ACTION_CANCEL;
    FakeHost f; memset(&f, 0, sizeof(f));
    StrongholdNativeGameplayHost h = full_host(&f);
    StrongholdNativeGameplayDispatch d;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_OK);
    assert(f.camera_calls == 1u && f.focus_calls == 1u);
    assert(f.camera_x == 1234 && f.cursor_y == 4567);
    assert(f.build_calls == 1u);
    assert(f.last_build == (STRONGHOLD_ACTION_CATEGORY | STRONGHOLD_ACTION_CONFIRM));
    assert(f.menu_calls == 1u && f.last_menu == STRONGHOLD_ACTION_OPEN_PAUSE);
    assert(f.cancel_calls == 1u);
    assert(d.unsupported_actions == 0u && d.failed_actions == 0u);
}

static void test_missing_original_host_callbacks_are_explicit(void)
{
    StrongholdGamepadState pad; memset(&pad, 0, sizeof(pad));
    StrongholdPadCommandOutput out; memset(&out, 0, sizeof(out));
    out.context = STRONGHOLD_PAD_CONTEXT_SQUAD;
    out.actions = STRONGHOLD_ACTION_ATTACK | STRONGHOLD_ACTION_STOP |
        STRONGHOLD_ACTION_CONFIRM;
    StrongholdNativeGameplayHost h; memset(&h, 0, sizeof(h));
    StrongholdNativeGameplayDispatch d;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_PARTIAL);
    assert(d.unsupported_actions == out.actions);
    assert(d.delivered_actions == 0u && d.failed_actions == 0u);
}

static void test_failed_game_host_transaction_is_not_reported_as_success(void)
{
    StrongholdGamepadState pad; memset(&pad, 0, sizeof(pad));
    StrongholdPadCommandOutput out; memset(&out, 0, sizeof(out));
    out.context = STRONGHOLD_PAD_CONTEXT_BUILD;
    out.actions = STRONGHOLD_ACTION_CONFIRM;
    FakeHost f; memset(&f, 0, sizeof(f)); f.fail_build = true;
    StrongholdNativeGameplayHost h = full_host(&f);
    StrongholdNativeGameplayDispatch d;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_PARTIAL);
    assert(d.failed_actions == STRONGHOLD_ACTION_CONFIRM);
    assert(d.delivered_actions == 0u);
}

static void test_confirm_is_routed_by_active_context(void)
{
    StrongholdGamepadState pad; memset(&pad, 0, sizeof(pad));
    StrongholdPadCommandOutput out; memset(&out, 0, sizeof(out));
    out.actions = STRONGHOLD_ACTION_CONFIRM;
    FakeHost f; memset(&f, 0, sizeof(f));
    StrongholdNativeGameplayHost h = full_host(&f);
    StrongholdNativeGameplayDispatch d;

    out.context = STRONGHOLD_PAD_CONTEXT_SQUAD;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_OK);
    assert(f.squad_calls == 1u && f.last_squad == STRONGHOLD_ACTION_CONFIRM);

    /* Y/Stop is a squad intent, not an unknown bit to drop at the bridge. */
    out.actions = STRONGHOLD_ACTION_STOP;
    out.selected_group = 2u;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_OK);
    assert(f.squad_calls == 2u && f.last_squad == STRONGHOLD_ACTION_STOP);
    assert(d.delivered_actions == STRONGHOLD_ACTION_STOP);
    assert(d.unsupported_actions == 0u);

    assert(f.menu_calls == 0u && f.build_calls == 0u);

    out.context = STRONGHOLD_PAD_CONTEXT_MENU;
    out.actions = STRONGHOLD_ACTION_CONFIRM;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_OK);
    assert(f.menu_calls == 1u && f.last_menu == STRONGHOLD_ACTION_CONFIRM);

    out.context = STRONGHOLD_PAD_CONTEXT_MAP;
    out.actions = STRONGHOLD_ACTION_OPEN_MAP;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_OK);
    assert(f.menu_calls == 2u && f.last_menu == STRONGHOLD_ACTION_OPEN_MAP);
    assert(d.delivered_actions == STRONGHOLD_ACTION_OPEN_MAP);
    assert(d.unsupported_actions == 0u);
    assert(f.squad_calls == 2u && f.build_calls == 0u);
}

static void test_unrouted_context_and_unknown_bits_are_reported(void)
{
    StrongholdGamepadState pad; memset(&pad, 0, sizeof(pad));
    StrongholdPadCommandOutput out; memset(&out, 0, sizeof(out));
    out.context = STRONGHOLD_PAD_CONTEXT_IDLE;
    const uint32_t unknown = UINT32_C(1) << 31;
    out.actions = STRONGHOLD_ACTION_CONFIRM | unknown;
    FakeHost f; memset(&f, 0, sizeof(f));
    StrongholdNativeGameplayHost h = full_host(&f);
    StrongholdNativeGameplayDispatch d;

    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_PARTIAL);
    assert(d.unsupported_actions == out.actions);
    assert(d.delivered_actions == 0u && d.failed_actions == 0u);
    assert(f.menu_calls == 0u && f.build_calls == 0u && f.squad_calls == 0u);
}

static void test_center_camera_is_dispatched_to_real_host(void)
{
    StrongholdGamepadState pad; memset(&pad, 0, sizeof(pad));
    pad.cursor_x_fp = 321 * 65536;
    pad.cursor_y_fp = 654 * 65536;
    StrongholdPadCommandOutput out; memset(&out, 0, sizeof(out));
    out.actions = STRONGHOLD_ACTION_CENTER_CAMERA;
    FakeHost f; memset(&f, 0, sizeof(f));
    StrongholdNativeGameplayHost h = full_host(&f);
    StrongholdNativeGameplayDispatch d;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_OK);
    assert(f.center_calls == 1u);
    assert(f.center_x == pad.cursor_x_fp && f.center_y == pad.cursor_y_fp);
    assert(d.delivered_actions == STRONGHOLD_ACTION_CENTER_CAMERA);
    assert(d.unsupported_actions == 0u);

    h.center_camera = NULL;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_PARTIAL);
    assert(d.unsupported_actions == STRONGHOLD_ACTION_CENTER_CAMERA);
}

static void test_group_select_and_assign_reach_squad_host(void)
{
    StrongholdGamepadState pad; memset(&pad, 0, sizeof(pad));
    StrongholdPadCommandOutput out; memset(&out, 0, sizeof(out));
    out.context = STRONGHOLD_PAD_CONTEXT_IDLE;
    out.selected_group = 3u;
    out.actions = STRONGHOLD_ACTION_GROUP_SELECT |
        STRONGHOLD_ACTION_GROUP_ASSIGN;
    FakeHost f; memset(&f, 0, sizeof(f));
    StrongholdNativeGameplayHost h = full_host(&f);
    StrongholdNativeGameplayDispatch d;

    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_OK);
    assert(f.squad_calls == 1u);
    assert(f.last_squad == out.actions);
    assert(d.delivered_actions == out.actions);
    assert(d.unsupported_actions == 0u && d.failed_actions == 0u);

    h.squad_actions = NULL;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_PARTIAL);
    assert(d.unsupported_actions == out.actions);
}

static void test_zoom_intents_are_acknowledged_by_camera_host(void)
{
    StrongholdGamepadState pad; memset(&pad, 0, sizeof(pad));
    StrongholdPadCommandOutput out; memset(&out, 0, sizeof(out));
    out.context = STRONGHOLD_PAD_CONTEXT_BUILD;
    out.zoom_level = 2u; out.zoom_axis_q1000 = -375;
    out.actions = STRONGHOLD_ACTION_ZOOM_CYCLE | STRONGHOLD_ACTION_ZOOM_FINE;
    FakeHost f; memset(&f, 0, sizeof(f));
    StrongholdNativeGameplayHost h = full_host(&f);
    StrongholdNativeGameplayDispatch d;
    assert(stronghold_native_gameplay_dispatch(&pad, &out, &h, &d) ==
        STRONGHOLD_NATIVE_BRIDGE_OK);
    assert(f.camera_calls == 1u);
    assert(d.delivered_actions == out.actions);
}

int main(void)
{
    test_routes_intents_without_fabricating_engine_calls();
    test_missing_original_host_callbacks_are_explicit();
    test_failed_game_host_transaction_is_not_reported_as_success();
    test_confirm_is_routed_by_active_context();
    test_unrouted_context_and_unknown_bits_are_reported();
    test_zoom_intents_are_acknowledged_by_camera_host();
    test_center_camera_is_dispatched_to_real_host();
    test_group_select_and_assign_reach_squad_host();
    puts("PASS: native gameplay bridge routes only to supplied host callbacks");
    return 0;
}
