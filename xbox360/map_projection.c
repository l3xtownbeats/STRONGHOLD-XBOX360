#include "map_projection.h"
#include <limits.h>
#include <stddef.h>

bool stronghold_map_project_tile(
    uint16_t screen_x, uint16_t screen_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y, StrongholdMapPixel *pixel)
{
    if (pixel == NULL)
        return false;
    pixel->x = 0;
    pixel->y = 0;
    if (screen_x > 400u || screen_y > 400u ||
        half_tile_width == 0u || half_tile_height == 0u)
        return false;

    const int64_t x = (int64_t)origin_x +
        ((int32_t)screen_x - (int32_t)screen_y) * (int64_t)half_tile_width;
    const int64_t y = (int64_t)origin_y +
        ((int32_t)screen_x + (int32_t)screen_y) * (int64_t)half_tile_height;
    if (x < INT32_MIN || x > INT32_MAX || y < INT32_MIN || y > INT32_MAX)
        return false;
    pixel->x = (int32_t)x;
    pixel->y = (int32_t)y;
    return true;
}
