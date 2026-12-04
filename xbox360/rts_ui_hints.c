#include "rts_ui_hints.h"

#include <stdio.h>

static const char *mode_name(StrongholdRtsMode mode)
{
    switch (mode) {
    case STRONGHOLD_RTS_BUILD: return "build";
    case STRONGHOLD_RTS_COMMAND: return "command";
    case STRONGHOLD_RTS_IDLE:
    default: return "idle";
    }
}

static const char *validation_name(StrongholdRtsBuildValidation validation)
{
    switch (validation) {
    case STRONGHOLD_RTS_BUILD_VALID: return "valid";
    case STRONGHOLD_RTS_BUILD_INVALID_ARGUMENT: return "invalid_argument";
    case STRONGHOLD_RTS_BUILD_FOCUS_INACTIVE: return "focus_inactive";
    case STRONGHOLD_RTS_BUILD_OUTSIDE_MAP: return "outside_map";
    case STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN: return "map_data_unknown";
    case STRONGHOLD_RTS_BUILD_WATER: return "water";
    case STRONGHOLD_RTS_BUILD_BLOCKED: return "blocked";
    case STRONGHOLD_RTS_BUILD_SLOPE: return "slope";
    case STRONGHOLD_RTS_BUILD_OCCUPIED: return "occupied";
    case STRONGHOLD_RTS_BUILD_ENEMY_BUILDING: return "enemy_building";
    case STRONGHOLD_RTS_BUILD_ENEMY_TERRITORY: return "enemy_territory";
    case STRONGHOLD_RTS_BUILD_UNKNOWN_FLAGS: return "unknown_flags";
    default: return "unknown";
    }
}

static const char *simulation_status_name(StrongholdRtsSimulationStatus status)
{
    switch (status) {
    case STRONGHOLD_RTS_SIM_OK: return "ok";
    case STRONGHOLD_RTS_SIM_INVALID_ARGUMENT: return "invalid_argument";
    case STRONGHOLD_RTS_SIM_WRONG_MODE: return "wrong_mode";
    case STRONGHOLD_RTS_SIM_WRONG_CATEGORY: return "wrong_category";
    case STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND: return "blueprint_not_found";
    case STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_SELECTED: return "blueprint_not_selected";
    case STRONGHOLD_RTS_SIM_FOCUS_INVALID: return "focus_invalid";
    case STRONGHOLD_RTS_SIM_BUILD_VALIDATION_FAILED: return "build_validation_failed";
    case STRONGHOLD_RTS_SIM_BUILD_QUEUE_FAILED: return "build_queue_failed";
    case STRONGHOLD_RTS_SIM_GROUP_NOT_FOUND: return "group_not_found";
    case STRONGHOLD_RTS_SIM_NO_LIVE_UNITS: return "no_live_units";
    case STRONGHOLD_RTS_SIM_ORDER_QUEUE_FULL: return "order_queue_full";
    case STRONGHOLD_RTS_SIM_SEQUENCE_EXHAUSTED: return "sequence_exhausted";
    case STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED: return "confirm_not_armed";
    case STRONGHOLD_RTS_SIM_NO_ACTION: return "no_action";
    default: return "unknown_status";
    }
}

static StrongholdRtsHintMessage message_for_validation(
    StrongholdRtsBuildValidation validation)
{
    switch (validation) {
    case STRONGHOLD_RTS_BUILD_OUTSIDE_MAP:
        return STRONGHOLD_RTS_HINT_OUTSIDE_MAP;
    case STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN:
        return STRONGHOLD_RTS_HINT_MAP_DATA_UNKNOWN;
    case STRONGHOLD_RTS_BUILD_WATER:
        return STRONGHOLD_RTS_HINT_WATER;
    case STRONGHOLD_RTS_BUILD_BLOCKED:
        return STRONGHOLD_RTS_HINT_BLOCKED;
    case STRONGHOLD_RTS_BUILD_SLOPE:
        return STRONGHOLD_RTS_HINT_SLOPE;
    case STRONGHOLD_RTS_BUILD_OCCUPIED:
        return STRONGHOLD_RTS_HINT_OCCUPIED;
    case STRONGHOLD_RTS_BUILD_ENEMY_BUILDING:
        return STRONGHOLD_RTS_HINT_ENEMY_BUILDING;
    case STRONGHOLD_RTS_BUILD_ENEMY_TERRITORY:
        return STRONGHOLD_RTS_HINT_ENEMY_TERRITORY;
    case STRONGHOLD_RTS_BUILD_UNKNOWN_FLAGS:
        return STRONGHOLD_RTS_HINT_UNKNOWN_FLAGS;
    case STRONGHOLD_RTS_BUILD_FOCUS_INACTIVE:
        return STRONGHOLD_RTS_HINT_FOCUS_INACTIVE;
    case STRONGHOLD_RTS_BUILD_INVALID_ARGUMENT:
    default:
        return STRONGHOLD_RTS_HINT_INVALID;
    }
}

static bool validation_is_uncertain(StrongholdRtsBuildValidation validation)
{
    return validation == STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN ||
           validation == STRONGHOLD_RTS_BUILD_UNKNOWN_FLAGS;
}

void stronghold_rts_ui_hints_update(
    const StrongholdRtsInputState *input,
    const StrongholdRtsWorldPoint *focus,
    const StrongholdRtsSimulationResult *preview_result,
    const StrongholdRtsSimulation *simulation,
    StrongholdRtsHintState *out)
{
    if (out == NULL)
        return;
    *out = (StrongholdRtsHintState){
        .color = STRONGHOLD_RTS_HINT_WHITE,
        .message = STRONGHOLD_RTS_HINT_NONE,
        .validation = STRONGHOLD_RTS_BUILD_INVALID_ARGUMENT,
        .failed_tile = UINT32_MAX
    };
    if (input == NULL || input->mode == STRONGHOLD_RTS_IDLE)
        return;

    out->visible = true;
    if (input->mode == STRONGHOLD_RTS_COMMAND) {
        out->color = STRONGHOLD_RTS_HINT_WHITE;
        out->message = STRONGHOLD_RTS_HINT_COMMAND_TARGET;
        out->confirm_enabled = focus != NULL && focus->valid;
        return;
    }

    if (input->mode != STRONGHOLD_RTS_BUILD) {
        out->color = STRONGHOLD_RTS_HINT_YELLOW;
        out->message = STRONGHOLD_RTS_HINT_INVALID;
        return;
    }

    if (preview_result != NULL) {
        out->validation = preview_result->validation;
        out->failed_tile = preview_result->failed_tile;
    }

    if (preview_result == NULL ||
        preview_result->status == STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_SELECTED ||
        preview_result->status == STRONGHOLD_RTS_SIM_BLUEPRINT_NOT_FOUND ||
        preview_result->status == STRONGHOLD_RTS_SIM_WRONG_CATEGORY) {
        out->color = STRONGHOLD_RTS_HINT_YELLOW;
        out->message = STRONGHOLD_RTS_HINT_SELECT_BUILDING;
        return;
    }

    if (preview_result->validation != STRONGHOLD_RTS_BUILD_VALID) {
        out->message = message_for_validation(preview_result->validation);
        out->color = validation_is_uncertain(preview_result->validation)
            ? STRONGHOLD_RTS_HINT_YELLOW : STRONGHOLD_RTS_HINT_RED;
        return;
    }

    const bool preview_identity_matches =
        focus != NULL && focus->valid &&
        simulation != NULL &&
        simulation->build_preview_tracking &&
        simulation->selected_blueprint_valid &&
        simulation->build_preview_target_tile == focus->serialized_tile &&
        simulation->build_preview_blueprint_id ==
            simulation->selected_blueprint_id;

    if (preview_result->status == STRONGHOLD_RTS_SIM_CONFIRM_NOT_ARMED ||
        simulation == NULL || !simulation->build_confirm_armed ||
        !preview_identity_matches) {
        out->color = STRONGHOLD_RTS_HINT_YELLOW;
        out->message = STRONGHOLD_RTS_HINT_HOLD_STEADY;
        out->stable_us = preview_identity_matches
            ? simulation->build_preview_stable_us : 0u;
        out->preview_armed = false;
        out->pulse_intensity_q16 = 32768u;
        return;
    }

    if (preview_result->status == STRONGHOLD_RTS_SIM_OK) {
        out->color = STRONGHOLD_RTS_HINT_GREEN;
        out->message = STRONGHOLD_RTS_HINT_BUILD_READY;
        out->stable_us = simulation->build_preview_stable_us;
        out->preview_armed = true;
        out->confirm_enabled = true;
        out->pulse_intensity_q16 = 65535u;
        return;
    }

    out->color = STRONGHOLD_RTS_HINT_YELLOW;
    out->message = STRONGHOLD_RTS_HINT_INVALID;
}

const char *stronghold_rts_ui_hint_text(StrongholdRtsHintMessage message)
{
    switch (message) {
    case STRONGHOLD_RTS_HINT_COMMAND_TARGET:
        return "Выберите точку и нажмите A: приказ отряду";
    case STRONGHOLD_RTS_HINT_SELECT_BUILDING:
        return "Выберите здание";
    case STRONGHOLD_RTS_HINT_HOLD_STEADY:
        return "Удерживайте курсор на месте";
    case STRONGHOLD_RTS_HINT_BUILD_READY:
        return "Место готово — нажмите A";
    case STRONGHOLD_RTS_HINT_OUTSIDE_MAP:
        return "За пределами карты";
    case STRONGHOLD_RTS_HINT_MAP_DATA_UNKNOWN:
        return "Данные карты недоступны";
    case STRONGHOLD_RTS_HINT_WATER:
        return "На воде строить нельзя";
    case STRONGHOLD_RTS_HINT_BLOCKED:
        return "Проход заблокирован";
    case STRONGHOLD_RTS_HINT_SLOPE:
        return "Слишком крутой склон";
    case STRONGHOLD_RTS_HINT_OCCUPIED:
        return "Место занято";
    case STRONGHOLD_RTS_HINT_ENEMY_BUILDING:
        return "Место занято вражеским зданием";
    case STRONGHOLD_RTS_HINT_ENEMY_TERRITORY:
        return "Вражеская территория";
    case STRONGHOLD_RTS_HINT_UNKNOWN_FLAGS:
        return "Неизвестные свойства клетки";
    case STRONGHOLD_RTS_HINT_FOCUS_INACTIVE:
        return "Нет активной точки";
    case STRONGHOLD_RTS_HINT_INVALID:
        return "Проверка строительства недоступна";
    case STRONGHOLD_RTS_HINT_NONE:
    default:
        return "";
    }
}

bool stronghold_rts_ui_hints_format_trace(
    uint64_t frame_id,
    const StrongholdRtsInputState *input,
    const StrongholdRtsWorldPoint *focus,
    const StrongholdRtsSimulationResult *preview_result,
    const StrongholdRtsHintState *hint,
    char *buffer,
    size_t capacity)
{
    if (input == NULL || hint == NULL || buffer == NULL || capacity == 0u)
        return false;

    const bool focus_valid = focus != NULL && focus->valid;
    const int32_t grid_x = focus_valid ? focus->grid_x : -1;
    const int32_t grid_y = focus_valid ? focus->grid_y : -1;
    const uint32_t tile = focus_valid ? focus->serialized_tile : UINT32_MAX;
    const char *validation = preview_result != NULL
        ? validation_name(preview_result->validation) : "none";
    const char *status = preview_result != NULL
        ? simulation_status_name(preview_result->status) : "none";
    const int written = snprintf(
        buffer, capacity,
        "RTS_FRAME frame=%llu mode=%s category=%u group=%u "
        "focus=%d,%d tile=%u validation=%s preview=%s "
        "hint=%u color=%u armed=%u failed_tile=%u",
        (unsigned long long)frame_id,
        mode_name(input->mode),
        (unsigned)input->category,
        (unsigned)input->selected_group,
        (int)grid_x, (int)grid_y,
        (unsigned)tile,
        validation, status,
        (unsigned)hint->message,
        (unsigned)hint->color,
        hint->preview_armed ? 1u : 0u,
        (unsigned)hint->failed_tile);
    return written >= 0 && (size_t)written < capacity;
}
