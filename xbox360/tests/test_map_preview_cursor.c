#include "map_preview_cursor.h"

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

enum { VIEW_W = 1280, VIEW_H = 720 };
#define Q16 65536u

static int32_t round_pixel(double value)
{
    return (int32_t)floor(value + 0.5);
}

static void test_every_preview_pixel(void)
{
    const double half_w = ((double)VIEW_W - 16.0) / 400.0;
    const double by_height = ((double)VIEW_H - 16.0) / 200.0;
    const double actual_half_w = half_w < by_height ? half_w : by_height;
    const double actual_half_h = actual_half_w * 0.5;
    const uint32_t half_w_q16 = (uint32_t)llround(actual_half_w * Q16);
    const uint32_t half_h_q16 = (uint32_t)llround(actual_half_h * Q16);

    for (uint32_t y = 0u; y < 200u; ++y) {
        for (uint32_t x = 0u; x < 200u; ++x) {
            const double center_x = (double)VIEW_W * 0.5 +
                ((double)x - (double)y) * actual_half_w;
            const double center_y = (double)VIEW_H * 0.5 +
                ((double)x + (double)y - 199.0) * actual_half_h;
            const int32_t px = round_pixel(center_x);
            const int32_t py = round_pixel(center_y);
            StrongholdMapPreviewHit hit;
            assert(stronghold_map_preview_cursor_to_tile(
                px, py, VIEW_W, VIEW_H, half_w_q16, half_h_q16, &hit));
            assert(hit.tile_x == x);
            assert(hit.tile_y == y);
            assert(hit.preview_pixel_index == y * 200u + x);
        }
    }
}


static void test_subpixel_tile_height(void)
{
    const uint32_t width = 640u;
    const uint32_t height = 480u;
    const double by_width = ((double)width - 16.0) / 400.0;
    const double by_height = ((double)height - 16.0) / 200.0;
    const double half_w = by_width < by_height ? by_width : by_height;
    const double half_h = half_w * 0.5;
    const uint32_t half_w_q16 = (uint32_t)llround(half_w * Q16);
    const uint32_t half_h_q16 = (uint32_t)llround(half_h * Q16);
    const int32_t px = round_pixel((double)width * 0.5);
    const int32_t py = round_pixel((double)height * 0.5 +
        (100.0 + 100.0 - 199.0) * half_h);

    assert(half_h_q16 > 0u && half_h_q16 < Q16);
    StrongholdMapPreviewHit hit;
    assert(stronghold_map_preview_cursor_to_tile(
        px, py, width, height, half_w_q16, half_h_q16, &hit));
    assert(hit.tile_x == 100u);
    assert(hit.tile_y == 100u);
    assert(hit.preview_pixel_index == 20100u);
}

int main(void)
{
    test_every_preview_pixel();
    test_subpixel_tile_height();

    const double half_w = ((double)VIEW_W - 16.0) / 400.0;
    const uint32_t hw = (uint32_t)llround(half_w * Q16);
    const uint32_t hh = (uint32_t)llround(half_w * 0.5 * Q16);
    StrongholdMapPreviewHit hit;

    assert(!stronghold_map_preview_cursor_to_tile(
        0, 0, VIEW_W, VIEW_H, hw, hh, &hit));
    assert(!stronghold_map_preview_cursor_to_tile(
        -1, 200, VIEW_W, VIEW_H, hw, hh, &hit));
    assert(!stronghold_map_preview_cursor_to_tile(
        VIEW_W, 200, VIEW_W, VIEW_H, hw, hh, &hit));
    assert(!stronghold_map_preview_cursor_to_tile(
        640, 360, VIEW_W, VIEW_H, 0u, hh, &hit));
    assert(!stronghold_map_preview_cursor_to_tile(
        640, 360, VIEW_W, VIEW_H, hw, 0u, &hit));
    assert(!stronghold_map_preview_cursor_to_tile(
        640, 360, VIEW_W, VIEW_H, Q16 - 1u, hh, &hit));
    assert(!stronghold_map_preview_cursor_to_tile(
        640, 360, VIEW_W, VIEW_H, hw, hh, NULL));

    puts("PASS: 40,000 preview tile centers invert against map_preview_mesh geometry");
    return 0;
}
