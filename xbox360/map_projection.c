#include "map_projection.h"
#include <limits.h>
#include <stddef.h>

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
