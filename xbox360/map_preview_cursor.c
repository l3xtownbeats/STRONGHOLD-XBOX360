#include "map_preview_cursor.h"

#include <stddef.h>

#define Q16_ONE 65536LL
#define MAX_VIEWPORT 4096u

static int64_t floor_div(int64_t numerator, int64_t denominator)
{
    int64_t quotient = numerator / denominator;
    if (numerator % denominator < 0)
        --quotient;
    return quotient;
}

static uint64_t abs_i64(int64_t value)
{
    return (uint64_t)(value < 0 ? -value : value);
}

bool stronghold_map_preview_cursor_to_tile(
    int32_t screen_x, int32_t screen_y,
    uint32_t screen_width, uint32_t screen_height,
    uint32_t half_tile_width_q16, uint32_t half_tile_height_q16,
    StrongholdMapPreviewHit *hit)
{
    if (hit == NULL)
        return false;
    *hit = (StrongholdMapPreviewHit){0};

    if (screen_width < 64u || screen_height < 64u ||
        screen_width > MAX_VIEWPORT || screen_height > MAX_VIEWPORT ||
        screen_x < 0 || screen_y < 0 ||
        (uint32_t)screen_x >= screen_width ||
        (uint32_t)screen_y >= screen_height ||
        half_tile_width_q16 < (uint32_t)Q16_ONE ||
        half_tile_height_q16 < (uint32_t)Q16_ONE ||
        half_tile_width_q16 > MAX_VIEWPORT * (uint32_t)Q16_ONE ||
        half_tile_height_q16 > MAX_VIEWPORT * (uint32_t)Q16_ONE)
        return false;

    const int64_t half_w = (int64_t)half_tile_width_q16;
    const int64_t half_h = (int64_t)half_tile_height_q16;
    const int64_t origin_x = (int64_t)screen_width * (Q16_ONE / 2);
    /* map_preview_mesh.c offsets the 200x200 grid by -199 half-heights. */
    const int64_t origin_y =
        (int64_t)screen_height * (Q16_ONE / 2) - 199 * half_h;
    const int64_t dx = (int64_t)screen_x * Q16_ONE - origin_x;
    const int64_t dy = (int64_t)screen_y * Q16_ONE - origin_y;
    const int64_t denominator = 2 * half_w * half_h;
    const int64_t numerator_x = dx * half_h + dy * half_w;
    const int64_t numerator_y = dy * half_w - dx * half_h;

    const int64_t tile_x =
        floor_div(numerator_x + denominator / 2, denominator);
    const int64_t tile_y =
        floor_div(numerator_y + denominator / 2, denominator);
    if (tile_x < 0 || tile_x >= STRONGHOLD_MAP_PREVIEW_CURSOR_SIDE ||
        tile_y < 0 || tile_y >= STRONGHOLD_MAP_PREVIEW_CURSOR_SIDE)
        return false;

    const int64_t error_x = numerator_x - tile_x * denominator;
    const int64_t error_y = numerator_y - tile_y * denominator;
    if (2u * abs_i64(error_x) > (uint64_t)denominator ||
        2u * abs_i64(error_y) > (uint64_t)denominator)
        return false;

    hit->tile_x = (uint16_t)tile_x;
    hit->tile_y = (uint16_t)tile_y;
    hit->preview_pixel_index =
        (uint32_t)tile_y * STRONGHOLD_MAP_PREVIEW_CURSOR_SIDE +
        (uint32_t)tile_x;
    return true;
}
