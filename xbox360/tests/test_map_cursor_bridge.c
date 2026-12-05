#include "map_cursor_bridge.h"
#include "map_tiles.h"

#include <assert.h>
#include <stdio.h>

static void check_round_trip(uint32_t index)
{
    StrongholdMapTilePosition pos;
    assert(stronghold_map_tile_position(index, &pos));
    StrongholdMapCursorHit hit;
    const int32_t origin_x = 640;
    const int32_t origin_y = 360;
    const uint16_t half_w = 16;
    const uint16_t half_h = 8;
    const int32_t screen_x = origin_x +
        ((int32_t)pos.tile_x - (int32_t)pos.tile_y) * half_w;
    const int32_t screen_y = origin_y +
        ((int32_t)pos.tile_x + (int32_t)pos.tile_y) * half_h;
    assert(stronghold_map_cursor_to_tile(
        screen_x, screen_y, 0, 0, origin_x, origin_y,
        half_w, half_h, &hit));
    assert(hit.tile_x == pos.tile_x);
    assert(hit.tile_y == pos.tile_y);
    assert(hit.serialized_index == index);
}

int main(void)
{
    /* Exhaustively prove inverse ordering for every serialized MAP tile. */
    for (uint32_t index = 0u; index < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++index)
        check_round_trip(index);

    StrongholdMapTilePosition pos;
    assert(stronghold_map_tile_position(40200u, &pos));
    StrongholdMapCursorHit hit;
    const int32_t ox = 640, oy = 360;
    const int32_t cx = ox + ((int32_t)pos.tile_x - pos.tile_y) * 16;
    const int32_t cy = oy + ((int32_t)pos.tile_x + pos.tile_y) * 8;
    assert(stronghold_map_cursor_to_tile(
        cx + 8, cy, 0, 0, ox, oy, 16, 8, &hit));
    assert(hit.serialized_index == 40200u);

    assert(!stronghold_map_cursor_to_tile(0, 0, 0, 0, ox, oy, 16, 8, &hit));
    assert(!stronghold_map_cursor_to_tile(cx, cy, 0, 0, ox, oy, 0, 8, &hit));
    assert(!stronghold_map_cursor_to_tile(cx, cy, 0, 0, ox, oy, 16, 0, &hit));
    assert(!stronghold_map_cursor_to_tile(cx, cy, 0, 0, ox, oy, 16, 8, NULL));

    /* Explicit pixel scroll is inverted without coupling to camera internals. */
    assert(stronghold_map_cursor_to_tile(
        cx - 37, cy + 19, 37, -19, ox, oy, 16, 8, &hit));
    assert(hit.serialized_index == 40200u);

    puts("PASS: screen pointer -> isometric lattice -> Stronghold serialized tile");
    return 0;
}
