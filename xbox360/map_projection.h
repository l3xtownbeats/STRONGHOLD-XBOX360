#ifndef STRONGHOLD_MAP_PROJECTION_H
#define STRONGHOLD_MAP_PROJECTION_H
#include <stdbool.h>
#include <stdint.h>

typedef struct { int32_t x; int32_t y; } StrongholdMapPixel;

bool stronghold_map_project_tile(
    uint16_t tile_x, uint16_t tile_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y, StrongholdMapPixel *pixel);

bool stronghold_map_project_vertex(
    uint16_t vertex_x, uint16_t vertex_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y, StrongholdMapPixel *pixel);

/*
 * Inverse of the isometric tile-center transform, including camera and zoom.
 * camera_tile_*_q16 are camera coordinates in 16.16 map-cell units.
 * Returns false for invalid parameters, out-of-domain pixels or points outside
 * the active 80,400-cell MAP diamond / requested mission-size bounds.
 */
bool stronghold_map_unproject_pixel(
    int32_t pixel_x, int32_t pixel_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y,
    uint32_t zoom_q16,
    int32_t camera_tile_x_q16, int32_t camera_tile_y_q16,
    uint16_t map_size,
    uint16_t *tile_x, uint16_t *tile_y,
    uint32_t *serialized_index);

#endif
