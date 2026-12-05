#include "gamepad_state.h"
#include "map_preview_cursor.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

enum { VIEW_W = 1280, VIEW_H = 720 };
#define Q16 65536u

int main(void)
{
    const uint32_t half_w_q16 =
        (uint32_t)(((double)(VIEW_W - 16) / 400.0) * Q16 + 0.5);
    const uint32_t half_h_q16 = half_w_q16 / 2u;

    StrongholdGamepadState state = {0};
    /* Tile (100,99) is centered one half-width right of viewport center. */
    state.cursor_x_fp = ((VIEW_W / 2) << 16) + (int32_t)half_w_q16;
    state.cursor_y_fp = (VIEW_H / 2) << 16;

    StrongholdGamepadSample sample = {0};
    StrongholdMapPreviewHit center_hit;
    assert(stronghold_map_preview_cursor_to_tile(
        state.cursor_x_fp >> 16, state.cursor_y_fp >> 16,
        VIEW_W, VIEW_H, half_w_q16, half_h_q16, &center_hit));
    assert(center_hit.preview_pixel_index ==
        (uint32_t)center_hit.tile_y * STRONGHOLD_MAP_PREVIEW_CURSOR_SIDE +
        center_hit.tile_x);

    const int32_t initial_x_fp = state.cursor_x_fp;
    const int32_t initial_y_fp = state.cursor_y_fp;
    sample.right_x = INT16_MAX;
    stronghold_gamepad_update(
        &state, &sample, VIEW_W, VIEW_H,
        32 << 16, 0, 0, 0);

    assert(state.cursor_x_fp > initial_x_fp);
    assert(state.cursor_y_fp == initial_y_fp);
    assert(state.focus_axis_x_q1000 > 0);
    assert(state.focus_axis_y_q1000 == 0);

    StrongholdMapPreviewHit moved_hit;
    assert(stronghold_map_preview_cursor_to_tile(
        state.cursor_x_fp >> 16, state.cursor_y_fp >> 16,
        VIEW_W, VIEW_H, half_w_q16, half_h_q16, &moved_hit));
    assert(moved_hit.preview_pixel_index ==
        (uint32_t)moved_hit.tile_y * STRONGHOLD_MAP_PREVIEW_CURSOR_SIDE +
        moved_hit.tile_x);
    assert(moved_hit.tile_x != center_hit.tile_x ||
           moved_hit.tile_y != center_hit.tile_y);

    /* A centered RS sample must remain inside the radial deadzone. */
    sample.right_x = 0;
    const int32_t centered_x_fp = state.cursor_x_fp;
    const int32_t centered_y_fp = state.cursor_y_fp;
    stronghold_gamepad_update(
        &state, &sample, VIEW_W, VIEW_H,
        32 << 16, 0, 0, 0);
    assert(state.cursor_x_fp == centered_x_fp);
    assert(state.cursor_y_fp == centered_y_fp);

    puts("PASS: RS focus input -> screen cursor -> 200x200 preview tile");
    return 0;
}
