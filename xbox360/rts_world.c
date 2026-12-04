#include "rts_world.h"

#include <limits.h>
#include <stddef.h>

#include "camera.h"
#include "map_projection.h"
#include "map_tiles.h"

static int32_t clamp_i64(int64_t value)
{
    if (value > INT32_MAX) return INT32_MAX;
    if (value < INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}

bool stronghold_rts_world_from_focus_for_map_size(
    const StrongholdRtsInputState *state,
    uint16_t map_size,
    StrongholdRtsWorldPoint *point)
{
    if (point == NULL)
        return false;
    *point = (StrongholdRtsWorldPoint){0};
    if (state == NULL || state->mode == STRONGHOLD_RTS_IDLE)
        return false;

    const int64_t grid_unit_fp =
        (int64_t)STRONGHOLD_RTS_WORLD_UNITS_PER_CELL * 65536;
    if (((int64_t)state->focus_x_fp % grid_unit_fp) != 0 ||
        ((int64_t)state->focus_y_fp % grid_unit_fp) != 0)
        return false;

    const int64_t gx = (int64_t)state->focus_x_fp / grid_unit_fp;
    const int64_t gy = (int64_t)state->focus_y_fp / grid_unit_fp;
    if (gx < 0 || gy < 0 || gx >= STRONGHOLD_MAP_TILE_SIDE ||
        gy >= STRONGHOLD_MAP_TILE_SIDE)
        return false;

    uint32_t serialized = 0u;
    if (!stronghold_map_tile_index_from_xy_for_size(
            (uint16_t)gx, (uint16_t)gy, map_size, &serialized))
        return false;

    const int64_t wx = gx * STRONGHOLD_RTS_WORLD_UNITS_PER_CELL;
    const int64_t wy = gy * STRONGHOLD_RTS_WORLD_UNITS_PER_CELL;
    if (wx > INT32_MAX || wy > INT32_MAX)
        return false;

    *point = (StrongholdRtsWorldPoint){
        .world_x = (int32_t)wx,
        .world_y = (int32_t)wy,
        .grid_x = (int32_t)gx,
        .grid_y = (int32_t)gy,
        .tile_x = (uint16_t)gx,
        .tile_y = (uint16_t)gy,
        .serialized_tile = serialized,
        .valid = true
    };
    return true;
}

bool stronghold_rts_world_from_screen_for_map_size(
    const StrongholdRtsInputState *state,
    uint16_t map_size,
    int32_t viewport_x, int32_t viewport_y,
    uint32_t viewport_width, uint32_t viewport_height,
    int32_t screen_x, int32_t screen_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    uint32_t zoom_q16,
    StrongholdRtsWorldPoint *point)
{
    if (point == NULL)
        return false;
    *point = (StrongholdRtsWorldPoint){0};
    if (state == NULL || state->mode == STRONGHOLD_RTS_IDLE ||
        viewport_width == 0u || viewport_height == 0u ||
        half_tile_width == 0u || half_tile_height == 0u ||
        zoom_q16 < STRONGHOLD_CAMERA_ZOOM_MIN_Q16 ||
        zoom_q16 > STRONGHOLD_CAMERA_ZOOM_MAX_Q16)
        return false;

    const int64_t viewport_right = (int64_t)viewport_x + viewport_width;
    const int64_t viewport_bottom = (int64_t)viewport_y + viewport_height;
    if ((int64_t)screen_x < viewport_x ||
        (int64_t)screen_x >= viewport_right ||
        (int64_t)screen_y < viewport_y ||
        (int64_t)screen_y >= viewport_bottom)
        return false;

    const int64_t origin_x = (int64_t)viewport_x + viewport_width / 2u;
    const int64_t origin_y = (int64_t)viewport_y + viewport_height / 2u;
    if (origin_x < INT32_MIN || origin_x > INT32_MAX ||
        origin_y < INT32_MIN || origin_y > INT32_MAX)
        return false;

    /* Camera state is Q16 Stronghold world units; MAP projection is Q16 cells. */
    const int32_t camera_tile_x_q16 =
        state->camera_x_fp / STRONGHOLD_RTS_WORLD_UNITS_PER_CELL;
    const int32_t camera_tile_y_q16 =
        state->camera_y_fp / STRONGHOLD_RTS_WORLD_UNITS_PER_CELL;
    uint16_t tile_x = 0u;
    uint16_t tile_y = 0u;
    uint32_t serialized_tile = 0u;
    if (!stronghold_map_unproject_pixel(
            screen_x, screen_y,
            half_tile_width, half_tile_height,
            (int32_t)origin_x, (int32_t)origin_y,
            zoom_q16, camera_tile_x_q16, camera_tile_y_q16,
            map_size, &tile_x, &tile_y, &serialized_tile))
        return false;

    *point = (StrongholdRtsWorldPoint){
        .world_x = (int32_t)tile_x * STRONGHOLD_RTS_WORLD_UNITS_PER_CELL,
        .world_y = (int32_t)tile_y * STRONGHOLD_RTS_WORLD_UNITS_PER_CELL,
        .grid_x = tile_x,
        .grid_y = tile_y,
        .tile_x = tile_x,
        .tile_y = tile_y,
        .serialized_tile = serialized_tile,
        .valid = true
    };
    return true;
}

bool stronghold_rts_world_from_screen(
    const StrongholdRtsInputState *state,
    int32_t viewport_x, int32_t viewport_y,
    uint32_t viewport_width, uint32_t viewport_height,
    int32_t screen_x, int32_t screen_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    uint32_t zoom_q16,
    StrongholdRtsWorldPoint *point)
{
    return stronghold_rts_world_from_screen_for_map_size(
        state, STRONGHOLD_MAP_MAX_SUPPORTED_SIZE,
        viewport_x, viewport_y, viewport_width, viewport_height,
        screen_x, screen_y, half_tile_width, half_tile_height,
        zoom_q16, point);
}

bool stronghold_rts_world_from_focus(
    const StrongholdRtsInputState *state,
    StrongholdRtsWorldPoint *point)
{
    return stronghold_rts_world_from_focus_for_map_size(
        state, STRONGHOLD_MAP_MAX_SUPPORTED_SIZE, point);
}

bool stronghold_rts_focus_project_for_map_size(
    const StrongholdRtsInputState *state,
    uint16_t map_size,
    int32_t viewport_x, int32_t viewport_y,
    uint32_t viewport_width, uint32_t viewport_height,
    uint16_t half_tile_width, uint16_t half_tile_height,
    uint32_t zoom_q16,
    StrongholdRtsFocusRect *rect)
{
    if (rect == NULL)
        return false;
    *rect = (StrongholdRtsFocusRect){0};
    if (state == NULL || state->mode == STRONGHOLD_RTS_IDLE ||
        viewport_width == 0u || viewport_height == 0u ||
        half_tile_width == 0u || half_tile_height == 0u ||
        zoom_q16 < STRONGHOLD_CAMERA_ZOOM_MIN_Q16 ||
        zoom_q16 > STRONGHOLD_CAMERA_ZOOM_MAX_Q16)
        return false;

    StrongholdRtsWorldPoint point;
    if (!stronghold_rts_world_from_focus_for_map_size(
            state, map_size, &point))
        return false;

    /* Camera and focus are Q16 Stronghold world units; one map cell is 32 units. */
    const int64_t camera_tile_x_q16 =
        (int64_t)state->camera_x_fp / STRONGHOLD_RTS_WORLD_UNITS_PER_CELL;
    const int64_t camera_tile_y_q16 =
        (int64_t)state->camera_y_fp / STRONGHOLD_RTS_WORLD_UNITS_PER_CELL;
    const int64_t dx_q16 =
        ((int64_t)point.tile_x * 65536 - camera_tile_x_q16) -
        ((int64_t)point.tile_y * 65536 - camera_tile_y_q16);
    const int64_t dy_q16 =
        ((int64_t)point.tile_x * 65536 - camera_tile_x_q16) +
        ((int64_t)point.tile_y * 65536 - camera_tile_y_q16);
    const int64_t delta_x_px =
        (dx_q16 * half_tile_width * zoom_q16) / (65536ll * 65536ll);
    const int64_t delta_y_px =
        (dy_q16 * half_tile_height * zoom_q16) / (65536ll * 65536ll);
    const int64_t sx = (int64_t)viewport_x +
        (int64_t)viewport_width / 2 + delta_x_px;
    const int64_t sy = (int64_t)viewport_y +
        (int64_t)viewport_height / 2 + delta_y_px;
    const int64_t half_w =
        ((int64_t)half_tile_width * zoom_q16) / 65536ll;
    const int64_t half_h =
        ((int64_t)half_tile_height * zoom_q16) / 65536ll;
    if (sx < INT32_MIN || sx > INT32_MAX ||
        sy < INT32_MIN || sy > INT32_MAX ||
        half_w > INT32_MAX || half_h > INT32_MAX)
        return false;

    rect->screen_x = (int32_t)sx;
    rect->screen_y = (int32_t)sy;
    rect->left = clamp_i64(sx - half_w);
    rect->right = clamp_i64(sx + half_w);
    rect->top = clamp_i64(sy - half_h);
    rect->bottom = clamp_i64(sy + half_h);
    rect->visible =
        rect->right >= viewport_x &&
        rect->bottom >= viewport_y &&
        rect->left < (int64_t)viewport_x + viewport_width &&
        rect->top < (int64_t)viewport_y + viewport_height;
    return true;
}

bool stronghold_rts_focus_project(
    const StrongholdRtsInputState *state,
    int32_t viewport_x, int32_t viewport_y,
    uint32_t viewport_width, uint32_t viewport_height,
    uint16_t half_tile_width, uint16_t half_tile_height,
    uint32_t zoom_q16,
    StrongholdRtsFocusRect *rect)
{
    return stronghold_rts_focus_project_for_map_size(
        state, STRONGHOLD_MAP_MAX_SUPPORTED_SIZE,
        viewport_x, viewport_y, viewport_width, viewport_height,
        half_tile_width, half_tile_height, zoom_q16, rect);
}

StrongholdRtsBuildValidation stronghold_rts_build_validate_for_map_size(
    const StrongholdRtsWorldPoint *point,
    uint16_t map_size,
    const StrongholdRtsBuildFootprint *footprint,
    StrongholdRtsCellQuery query,
    void *query_context,
    uint32_t *failed_tile)
{
    if (failed_tile != NULL)
        *failed_tile = UINT32_MAX;
    if (point == NULL || footprint == NULL || query == NULL ||
        footprint->footprint_width == 0u ||
        footprint->footprint_height == 0u ||
        footprint->footprint_width > STRONGHOLD_RTS_BUILD_MAX_FOOTPRINT_SIDE ||
        footprint->footprint_height > STRONGHOLD_RTS_BUILD_MAX_FOOTPRINT_SIDE ||
        footprint->rotation > 3u)
        return STRONGHOLD_RTS_BUILD_INVALID_ARGUMENT;
    if (!point->valid)
        return STRONGHOLD_RTS_BUILD_FOCUS_INACTIVE;

    uint32_t point_index = 0u;
    if (!stronghold_map_tile_index_from_xy_for_size(
            point->tile_x, point->tile_y, map_size, &point_index) ||
        point_index != point->serialized_tile ||
        point->world_x != (int32_t)point->tile_x *
            STRONGHOLD_RTS_WORLD_UNITS_PER_CELL ||
        point->world_y != (int32_t)point->tile_y *
            STRONGHOLD_RTS_WORLD_UNITS_PER_CELL)
        return STRONGHOLD_RTS_BUILD_INVALID_ARGUMENT;

    uint32_t width = footprint->footprint_width;
    uint32_t height = footprint->footprint_height;
    if ((footprint->rotation & 1u) != 0u) {
        const uint32_t swap = width;
        width = height;
        height = swap;
    }

    uint16_t minimum_height = UINT16_MAX;
    uint16_t maximum_height = 0u;
    for (uint32_t y = 0u; y < height; ++y) {
        for (uint32_t x = 0u; x < width; ++x) {
            const uint32_t tx = (uint32_t)point->tile_x + x;
            const uint32_t ty = (uint32_t)point->tile_y + y;
            uint32_t serialized = UINT32_MAX;
            if (tx >= STRONGHOLD_MAP_TILE_SIDE ||
                ty >= STRONGHOLD_MAP_TILE_SIDE ||
                !stronghold_map_tile_index_from_xy_for_size(
                    (uint16_t)tx, (uint16_t)ty, map_size, &serialized)) {
                if (failed_tile != NULL)
                    *failed_tile = UINT32_MAX;
                return STRONGHOLD_RTS_BUILD_OUTSIDE_MAP;
            }

            StrongholdRtsCellFacts facts = {0};
            if (!query(query_context, (uint16_t)tx, (uint16_t)ty, &facts)) {
                if (failed_tile != NULL)
                    *failed_tile = serialized;
                return STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN;
            }
            if ((facts.known_mask & ~STRONGHOLD_RTS_CELL_FACT_KNOWN_MASK) != 0u ||
                (facts.known_mask & STRONGHOLD_RTS_CELL_FACT_REQUIRED) !=
                    STRONGHOLD_RTS_CELL_FACT_REQUIRED) {
                if (failed_tile != NULL)
                    *failed_tile = serialized;
                return STRONGHOLD_RTS_BUILD_MAP_DATA_UNKNOWN;
            }
            if ((facts.flags & ~STRONGHOLD_RTS_CELL_KNOWN_FLAGS) != 0u) {
                if (failed_tile != NULL)
                    *failed_tile = serialized;
                return STRONGHOLD_RTS_BUILD_UNKNOWN_FLAGS;
            }
            if ((facts.flags & STRONGHOLD_RTS_CELL_WATER) != 0u) {
                if (failed_tile != NULL) *failed_tile = serialized;
                return STRONGHOLD_RTS_BUILD_WATER;
            }
            if ((facts.flags & STRONGHOLD_RTS_CELL_BLOCKED) != 0u) {
                if (failed_tile != NULL) *failed_tile = serialized;
                return STRONGHOLD_RTS_BUILD_BLOCKED;
            }
            if ((facts.flags & STRONGHOLD_RTS_CELL_OCCUPIED) != 0u) {
                if (failed_tile != NULL) *failed_tile = serialized;
                return STRONGHOLD_RTS_BUILD_OCCUPIED;
            }
            if ((facts.flags & STRONGHOLD_RTS_CELL_ENEMY_BUILDING) != 0u) {
                if (failed_tile != NULL) *failed_tile = serialized;
                return STRONGHOLD_RTS_BUILD_ENEMY_BUILDING;
            }
            if ((facts.flags & STRONGHOLD_RTS_CELL_ENEMY_TERRITORY) != 0u) {
                if (failed_tile != NULL) *failed_tile = serialized;
                return STRONGHOLD_RTS_BUILD_ENEMY_TERRITORY;
            }
            if (facts.terrain_height < minimum_height)
                minimum_height = facts.terrain_height;
            if (facts.terrain_height > maximum_height)
                maximum_height = facts.terrain_height;
        }
    }

    if ((uint32_t)maximum_height - minimum_height >
        footprint->max_height_delta)
        return STRONGHOLD_RTS_BUILD_SLOPE;
    return STRONGHOLD_RTS_BUILD_VALID;
}

StrongholdRtsBuildValidation stronghold_rts_build_validate(
    const StrongholdRtsWorldPoint *point,
    const StrongholdRtsBuildFootprint *footprint,
    StrongholdRtsCellQuery query,
    void *query_context,
    uint32_t *failed_tile)
{
    return stronghold_rts_build_validate_for_map_size(
        point, STRONGHOLD_MAP_MAX_SUPPORTED_SIZE, footprint,
        query, query_context, failed_tile);
}

const char *stronghold_rts_build_validation_name(
    StrongholdRtsBuildValidation validation)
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
    default: return "unknown_validation";
    }
}
