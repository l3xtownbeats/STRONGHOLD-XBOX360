#include "map_cursor_bridge.h"

#include <stddef.h>

#include "map_tiles.h"

static int64_t floor_div(int64_t numerator, int64_t denominator)
{
    int64_t quotient = numerator / denominator;
    const int64_t remainder = numerator % denominator;
    if (remainder < 0)
        --quotient;
    return quotient;
}

static uint64_t abs_i64(int64_t value)
{
    return (uint64_t)(value < 0 ? -value : value);
}

static bool tile_to_serialized(uint32_t tile_x, uint32_t tile_y,
                               uint32_t *serialized_index)
{
    if (serialized_index == NULL || tile_x >= 400u || tile_y >= 400u)
        return false;

    uint32_t index;
    if (tile_x < 200u) {
        const uint32_t center_offset = 199u - tile_x;
        if (tile_y < center_offset)
            return false;
        const uint32_t column = tile_y - center_offset;
        const uint32_t row_length = 2u * (tile_x + 1u);
        if (column >= row_length)
            return false;
        index = tile_x * (tile_x + 1u) + column;
    } else {
        const uint32_t reversed_row = 399u - tile_x;
        const uint32_t center_offset = tile_x - 200u;
        if (tile_y < center_offset)
            return false;
        const uint32_t column = tile_y - center_offset;
        const uint32_t row_length = 2u * (reversed_row + 1u);
        if (column >= row_length)
            return false;
        const uint32_t reversed_column = row_length - 1u - column;
        const uint32_t reversed_index =
            reversed_row * (reversed_row + 1u) + reversed_column;
        index = (STRONGHOLD_MAP_SERIALIZED_TILE_COUNT - 1u) - reversed_index;
    }

    *serialized_index = index;
    return true;
}

bool stronghold_map_cursor_to_tile(
    int32_t screen_x, int32_t screen_y,
    int32_t scroll_x, int32_t scroll_y,
    int32_t origin_x, int32_t origin_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    StrongholdMapCursorHit *hit)
{
    if (hit == NULL)
        return false;
    *hit = (StrongholdMapCursorHit){0};
    if (half_tile_width == 0u || half_tile_height == 0u)
        return false;

    const int64_t dx = (int64_t)screen_x + scroll_x - origin_x;
    const int64_t dy = (int64_t)screen_y + scroll_y - origin_y;
    const int64_t denominator =
        2 * (int64_t)half_tile_width * (int64_t)half_tile_height;
    const int64_t numerator_x =
        dx * (int64_t)half_tile_height +
        dy * (int64_t)half_tile_width;
    const int64_t numerator_y =
        dy * (int64_t)half_tile_width -
        dx * (int64_t)half_tile_height;

    /* Nearest integer lattice coordinate; exact edge ties go to the higher cell. */
    const int64_t tile_x = floor_div(numerator_x + denominator / 2, denominator);
    const int64_t tile_y = floor_div(numerator_y + denominator / 2, denominator);
    if (tile_x < 0 || tile_x >= 400 || tile_y < 0 || tile_y >= 400)
        return false;

    const int64_t error_x = numerator_x - tile_x * denominator;
    const int64_t error_y = numerator_y - tile_y * denominator;
    if (2u * abs_i64(error_x) > (uint64_t)denominator ||
        2u * abs_i64(error_y) > (uint64_t)denominator)
        return false;

    uint32_t serialized_index = 0u;
    if (!tile_to_serialized((uint32_t)tile_x, (uint32_t)tile_y,
                            &serialized_index))
        return false;

    hit->tile_x = (uint16_t)tile_x;
    hit->tile_y = (uint16_t)tile_y;
    hit->serialized_index = serialized_index;
    return true;
}
