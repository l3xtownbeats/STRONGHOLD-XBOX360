#include "map_projection.h"
#include <limits.h>
#include <stddef.h>

#include "map_tiles.h"

#define STRONGHOLD_Q16_ONE INT64_C(65536)
#define STRONGHOLD_Q16_ONE_SQUARED INT64_C(4294967296)
#define STRONGHOLD_PICK_MAX_PIXEL_DELTA INT64_C(1048576)

static bool round_q16_to_tile(int64_t value_q16, uint16_t *tile)
{
    if (tile == NULL)
        return false;
    const int64_t rounded = value_q16 >= 0
        ? (value_q16 + STRONGHOLD_Q16_ONE / 2) / STRONGHOLD_Q16_ONE
        : -((-value_q16 + STRONGHOLD_Q16_ONE / 2) / STRONGHOLD_Q16_ONE);
    if (rounded < 0 || rounded >= STRONGHOLD_MAP_TILE_SIDE)
        return false;
    *tile = (uint16_t)rounded;
    return true;
}

bool stronghold_map_unproject_pixel(
    int32_t pixel_x, int32_t pixel_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y,
    uint32_t zoom_q16,
    int32_t camera_tile_x_q16, int32_t camera_tile_y_q16,
    uint16_t map_size,
    uint16_t *tile_x, uint16_t *tile_y,
    uint32_t *serialized_index)
{
    if (tile_x != NULL)
        *tile_x = 0u;
    if (tile_y != NULL)
        *tile_y = 0u;
    if (serialized_index != NULL)
        *serialized_index = 0u;
    if (tile_x == NULL || tile_y == NULL || serialized_index == NULL ||
        half_tile_width == 0u || half_tile_height == 0u || zoom_q16 == 0u)
        return false;

    const int64_t dx = (int64_t)pixel_x - origin_x;
    const int64_t dy = (int64_t)pixel_y - origin_y;
    if (dx < -STRONGHOLD_PICK_MAX_PIXEL_DELTA ||
        dx > STRONGHOLD_PICK_MAX_PIXEL_DELTA ||
        dy < -STRONGHOLD_PICK_MAX_PIXEL_DELTA ||
        dy > STRONGHOLD_PICK_MAX_PIXEL_DELTA)
        return false;

    const int64_t denominator_x =
        (int64_t)half_tile_width * (int64_t)zoom_q16;
    const int64_t denominator_y =
        (int64_t)half_tile_height * (int64_t)zoom_q16;
    if (denominator_x <= 0 || denominator_y <= 0)
        return false;

    /* Undo the exact Q16 scale used by stronghold_rts_focus_project(). */
    const int64_t projected_x_q16 =
        (dx * STRONGHOLD_Q16_ONE_SQUARED) / denominator_x;
    const int64_t projected_y_q16 =
        (dy * STRONGHOLD_Q16_ONE_SQUARED) / denominator_y;

    const int64_t grid_x_q16 =
        (projected_x_q16 + projected_y_q16) / 2 +
        camera_tile_x_q16;
    const int64_t grid_y_q16 =
        (projected_y_q16 - projected_x_q16) / 2 +
        camera_tile_y_q16;
    if (!round_q16_to_tile(grid_x_q16, tile_x) ||
        !round_q16_to_tile(grid_y_q16, tile_y)) {
        *tile_x = 0u;
        *tile_y = 0u;
        return false;
    }

    if (!stronghold_map_tile_index_from_xy_for_size(
            *tile_x, *tile_y, map_size, serialized_index)) {
        *tile_x = 0u;
        *tile_y = 0u;
        *serialized_index = 0u;
        return false;
    }
    return true;
}

static bool project_grid_point(
    uint16_t grid_x, uint16_t grid_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y, StrongholdMapPixel *pixel)
{
    if (pixel == NULL)
        return false;
    pixel->x = 0;
    pixel->y = 0;
    if (half_tile_width == 0u || half_tile_height == 0u)
        return false;

    const int64_t x = (int64_t)origin_x +
        ((int32_t)grid_x - (int32_t)grid_y) * (int64_t)half_tile_width;
    const int64_t y = (int64_t)origin_y +
        ((int32_t)grid_x + (int32_t)grid_y) * (int64_t)half_tile_height;
    if (x < INT32_MIN || x > INT32_MAX ||
        y < INT32_MIN || y > INT32_MAX)
        return false;

    pixel->x = (int32_t)x;
    pixel->y = (int32_t)y;
    return true;
}

bool stronghold_map_project_tile(
    uint16_t tile_x, uint16_t tile_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y, StrongholdMapPixel *pixel)
{
    if (tile_x >= 400u || tile_y >= 400u) {
        if (pixel != NULL)
            *pixel = (StrongholdMapPixel){ 0, 0 };
        return false;
    }
    return project_grid_point(tile_x, tile_y, half_tile_width,
                              half_tile_height, origin_x, origin_y, pixel);
}

bool stronghold_map_project_vertex(
    uint16_t vertex_x, uint16_t vertex_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y, StrongholdMapPixel *pixel)
{
    if (vertex_x > 400u || vertex_y > 400u) {
        if (pixel != NULL)
            *pixel = (StrongholdMapPixel){ 0, 0 };
        return false;
    }
    return project_grid_point(vertex_x, vertex_y, half_tile_width,
                              half_tile_height, origin_x, origin_y, pixel);
}
