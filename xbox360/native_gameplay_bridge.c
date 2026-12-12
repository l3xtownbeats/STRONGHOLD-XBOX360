#include "native_gameplay_bridge.h"

#include <string.h>

#define MENU_ACTIONS (STRONGHOLD_ACTION_OPEN_PAUSE | \
    STRONGHOLD_ACTION_RESUME | STRONGHOLD_ACTION_OPEN_SETTINGS | \
    STRONGHOLD_ACTION_APPLY_SETTINGS | STRONGHOLD_ACTION_MENU_UP | \
    STRONGHOLD_ACTION_MENU_DOWN | STRONGHOLD_ACTION_MENU_LEFT | \
    STRONGHOLD_ACTION_MENU_RIGHT | STRONGHOLD_ACTION_MENU_BACK | \
    STRONGHOLD_ACTION_MENU_HOME | STRONGHOLD_ACTION_OPEN_MAP)

#define BUILD_ACTIONS (STRONGHOLD_ACTION_CATEGORY | STRONGHOLD_ACTION_TEMPLATE | \
    STRONGHOLD_ACTION_NEXT_BUILDING)

#define SQUAD_ACTIONS (STRONGHOLD_ACTION_GROUP_NEXT | STRONGHOLD_ACTION_GROUP_PREV | \
    STRONGHOLD_ACTION_GROUP_SELECT | STRONGHOLD_ACTION_GROUP_ASSIGN | \
    STRONGHOLD_ACTION_PATROL_HOLD | STRONGHOLD_ACTION_ATTACK | \
    STRONGHOLD_ACTION_STOP | STRONGHOLD_ACTION_SQUAD_TYPE)

static void record_callback(uint32_t actions, bool callback_present,
    bool callback_succeeded, StrongholdNativeGameplayDispatch *result)
{
    if (actions == 0u)
        return;
    if (!callback_present)
        result->unsupported_actions |= actions;
    else if (!callback_succeeded)
        result->failed_actions |= actions;
    else
        result->delivered_actions |= actions;
}

StrongholdNativeGameplayBridgeStatus stronghold_native_gameplay_dispatch(
    const StrongholdGamepadState *pad,
    const StrongholdPadCommandOutput *commands,
    const StrongholdNativeGameplayHost *host,
    StrongholdNativeGameplayDispatch *result)
{
    uint32_t routed_actions = 0u;

    if (result == NULL)
        return STRONGHOLD_NATIVE_BRIDGE_INVALID_ARGUMENT;
    memset(result, 0, sizeof(*result));
    if (pad == NULL || commands == NULL || host == NULL)
        return STRONGHOLD_NATIVE_BRIDGE_INVALID_ARGUMENT;

    if (host->camera_tick != NULL) {
        result->camera_delivered = host->camera_tick(host->context,
            pad->camera_x_fp, pad->camera_y_fp, commands->zoom_level,
            commands->zoom_axis_q1000, commands->camera_boost);
        result->camera_failed = !result->camera_delivered;
    } else {
        result->camera_unsupported = true;
    }
    if (host->focus_tick != NULL) {
        result->focus_delivered = host->focus_tick(host->context,
            pad->cursor_x_fp, pad->cursor_y_fp);
        result->focus_failed = !result->focus_delivered;
    } else {
        result->focus_unsupported = true;
    }

    const uint32_t camera_actions = commands->actions &
        (STRONGHOLD_ACTION_ZOOM_CYCLE | STRONGHOLD_ACTION_ZOOM_FINE);
    routed_actions |= camera_actions;
    if (camera_actions != 0u)
        record_callback(camera_actions, host->camera_tick != NULL,
            host->camera_tick != NULL && result->camera_delivered, result);

    uint32_t menu = commands->actions & MENU_ACTIONS;
    if (commands->context == STRONGHOLD_PAD_CONTEXT_MENU ||
        commands->context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
        commands->context == STRONGHOLD_PAD_CONTEXT_SETTINGS)
        menu |= commands->actions & STRONGHOLD_ACTION_CONFIRM;
    routed_actions |= menu;
    if (menu != 0u)
        record_callback(menu, host->menu_actions != NULL,
            host->menu_actions != NULL && host->menu_actions(host->context, menu), result);

    uint32_t build = commands->actions & BUILD_ACTIONS;
    if (commands->context == STRONGHOLD_PAD_CONTEXT_BUILD ||
        commands->context == STRONGHOLD_PAD_CONTEXT_TEMPLATE)
        build |= commands->actions & STRONGHOLD_ACTION_CONFIRM;
    routed_actions |= build;
    if (build != 0u)
        record_callback(build, host->build_actions != NULL,
            host->build_actions != NULL && host->build_actions(host->context, build,
                commands->category, commands->template_kind), result);

    uint32_t squad = commands->actions & SQUAD_ACTIONS;
    if (commands->context == STRONGHOLD_PAD_CONTEXT_SQUAD)
        squad |= commands->actions & STRONGHOLD_ACTION_CONFIRM;
    routed_actions |= squad;
    if (squad != 0u)
        record_callback(squad, host->squad_actions != NULL,
            host->squad_actions != NULL && host->squad_actions(host->context, squad,
                commands->selected_group, commands->squad_type_slot,
                commands->patrol_mode, commands->attack_mode), result);

    const uint32_t center = commands->actions & STRONGHOLD_ACTION_CENTER_CAMERA;
    routed_actions |= center;
    if (center != 0u)
        record_callback(center, host->center_camera != NULL,
            host->center_camera != NULL && host->center_camera(host->context,
                pad->cursor_x_fp, pad->cursor_y_fp), result);

    const uint32_t context = commands->actions & STRONGHOLD_ACTION_TOGGLE_MODE;
    routed_actions |= context;
    if (context != 0u)
        record_callback(context, host->context_actions != NULL,
            host->context_actions != NULL && host->context_actions(host->context,
                context, commands->context), result);

    const uint32_t cancel = commands->actions & STRONGHOLD_ACTION_CANCEL;
    routed_actions |= cancel;
    if (cancel != 0u)
        record_callback(cancel, host->cancel != NULL,
            host->cancel != NULL && host->cancel(host->context), result);

    const uint32_t reset = commands->actions & STRONGHOLD_ACTION_RESET;
    routed_actions |= reset;
    if (reset != 0u)
        record_callback(reset, host->reset != NULL,
            host->reset != NULL && host->reset(host->context), result);

    /* Any action not assigned to a callback in the active context is explicit
     * unsupported input. Never silently drop stale, unknown, or context-invalid
     * command bits at the native gameplay boundary. */
    result->unsupported_actions |= commands->actions & ~routed_actions;

    if (result->unsupported_actions != 0u || result->failed_actions != 0u ||
        result->camera_unsupported || result->focus_unsupported ||
        result->camera_failed || result->focus_failed)
        return STRONGHOLD_NATIVE_BRIDGE_PARTIAL;
    return STRONGHOLD_NATIVE_BRIDGE_OK;
}
