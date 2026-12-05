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

static int64_t divide_round_nearest(int64_t numerator, int64_t denominator)
{
    if (numerator >= 0)
        return (numerator + denominator / 2) / denominator;
    return -((-numerator + denominator / 2) / denominator);
}

bool stronghold_map_unproject_pixel(
    int32_t pixel_x, int32_t pixel_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y,
    uint16_t *tile_x, uint16_t *tile_y)
{
    if (tile_x != NULL) *tile_x = 0u;
    if (tile_y != NULL) *tile_y = 0u;
    if (tile_x == NULL || tile_y == NULL || tile_x == tile_y ||
        half_tile_width == 0u || half_tile_height == 0u)
        return false;

    const int64_t dx = (int64_t)pixel_x - origin_x;
    const int64_t dy = (int64_t)pixel_y - origin_y;
    const int64_t width = half_tile_width;
    const int64_t height = half_tile_height;
    const int64_t denominator = 2 * width * height;

    /* Inverse of x=(tile_x-tile_y)*half_w, y=(tile_x+tile_y)*half_h. */
    const int64_t tile_x_numerator = dx * height + dy * width;
    const int64_t tile_y_numerator = dy * width - dx * height;
    const int64_t snapped_x = divide_round_nearest(tile_x_numerator, denominator);
    const int64_t snapped_y = divide_round_nearest(tile_y_numerator, denominator);

    if (snapped_x < 0 || snapped_x >= 400 ||
        snapped_y < 0 || snapped_y >= 400)
        return false;

    /* Valid Stronghold MAP cells form the serialized 400-row diamond:
       row<200: y in [199-row, 200+row];
       row>=200: y in [row-200, 599-row]. */
    const int64_t low_y = snapped_x < 200
        ? 199 - snapped_x : snapped_x - 200;
    const int64_t high_y = snapped_x < 200
        ? 200 + snapped_x : 599 - snapped_x;
    if (snapped_y < low_y || snapped_y > high_y)
        return false;

    *tile_x = (uint16_t)snapped_x;
    *tile_y = (uint16_t)snapped_y;
    return true;
}
