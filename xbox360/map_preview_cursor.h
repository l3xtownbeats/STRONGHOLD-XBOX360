#ifndef STRONGHOLD_MAP_PREVIEW_CURSOR_H
#define STRONGHOLD_MAP_PREVIEW_CURSOR_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STRONGHOLD_MAP_PREVIEW_CURSOR_SIDE = 200,
    STRONGHOLD_MAP_PREVIEW_CURSOR_TILE_COUNT = 40000
};

typedef struct {
    uint16_t tile_x;
    uint16_t tile_y;
    uint32_t preview_pixel_index;
} StrongholdMapPreviewHit;

/*
 * Invert the exact 200x200 isometric layout emitted by map_preview_mesh.c.
 * Half-tile extents are Q16 pixels from StrongholdMapPreviewMeshResult.
 * This addresses the rendered diagnostic preview only; it is not the
 * 400x400 serialized gameplay MAP coordinate bridge.
 */
bool stronghold_map_preview_cursor_to_tile(
    int32_t screen_x, int32_t screen_y,
    uint32_t screen_width, uint32_t screen_height,
    uint32_t half_tile_width_q16, uint32_t half_tile_height_q16,
    StrongholdMapPreviewHit *hit);

#endif
