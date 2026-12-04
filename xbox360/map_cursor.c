#include "map_cursor.h"

static int64_t round_div_nearest(int64_t numerator, int64_t denominator)
{
    const int64_t half = denominator / 2;
    if (numerator >= 0)
        return (numerator + half) / denominator;
    return -(((-numerator) + half) / denominator);
}

bool stronghold_map_pick_tile(
    int32_t screen_x,
    int32_t screen_y,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    int32_t map_origin_screen_x,
    int32_t map_origin_screen_y,
    uint32_t *serialized_index,
    StrongholdMapTilePosition *position)
{
    if (serialized_index != NULL)
        *serialized_index = 0u;
    if (position != NULL)
        *position = (StrongholdMapTilePosition){0};

    if (serialized_index == NULL || position == NULL ||
        half_tile_width == 0u || half_tile_height == 0u)
        return false;

    const int64_t dx = (int64_t)screen_x - map_origin_screen_x;
    const int64_t dy = (int64_t)screen_y - map_origin_screen_y;
    const int64_t width = half_tile_width;
    const int64_t height = half_tile_height;
    const int64_t denominator = 2 * width * height;

    /* Inverse of the affine map projection used by map_projection.c. */
    const int64_t tile_x_numerator = dx * height + dy * width;
    const int64_t tile_y_numerator = dy * width - dx * height;
    const int64_t tile_x = round_div_nearest(tile_x_numerator, denominator);
    const int64_t tile_y = round_div_nearest(tile_y_numerator, denominator);

    if (tile_x < 0 || tile_y < 0 ||
        tile_x >= STRONGHOLD_MAP_TILE_SIDE ||
        tile_y >= STRONGHOLD_MAP_TILE_SIDE)
        return false;

    uint32_t index = 0u;
    StrongholdMapTilePosition resolved = {0};
    if (!stronghold_map_tile_index(
            (uint16_t)tile_x, (uint16_t)tile_y, &index) ||
        !stronghold_map_tile_position(index, &resolved))
        return false;

    *serialized_index = index;
    *position = resolved;
    return true;
}
