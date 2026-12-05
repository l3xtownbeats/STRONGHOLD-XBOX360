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
 * Inverse isometric projection for controller focus.
 * Returns the nearest valid serialized Stronghold MAP tile coordinate.
 * Pixels outside the 80,400-tile diamond are rejected; no terrain semantics
 * or 32-world-unit scale are inferred here.
 */
bool stronghold_map_unproject_pixel(
    int32_t pixel_x, int32_t pixel_y,
    uint16_t half_tile_width, uint16_t half_tile_height,
    int32_t origin_x, int32_t origin_y,
    uint16_t *tile_x, uint16_t *tile_y);

#endif
