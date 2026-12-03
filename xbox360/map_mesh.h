#ifndef STRONGHOLD_MAP_MESH_H
#define STRONGHOLD_MAP_MESH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_render.h"

typedef struct {
    float x;
    float y;
    float u;
    float v;
} StrongholdMapMeshVertex;

typedef struct {
    float u0;
    float v0;
    float u1;
    float v1;
} StrongholdMapTileUv;

typedef struct {
    size_t visible_tiles;
    size_t vertex_count;
    size_t index_count;
} StrongholdMapMeshResult;

/*
 * Builds one depth-ordered, indexed sprite mesh from the validated MAP layer.
 * Atlas interpretation is supplied explicitly by the bake pipeline through
 * tile_uvs; this module never guesses tile IDs, atlas dimensions or UV layout.
 *
 * Each visible tile contributes four vertices and six 32-bit indices. On
 * Xenon, native big-endian uint32_t storage is directly consumable by Xenos.
 * The caller uploads the arrays once and may split indexed draws into packets
 * of at most 65,535 indices as required by XSDK.
 *
 * The function preflights every tile, UV rectangle and capacity before it
 * writes either output array. No allocation occurs in this function.
 */
bool stronghold_map_mesh_build(
    const StrongholdMapTileLayer *layer,
    uint16_t half_tile_width,
    uint16_t half_tile_height,
    int32_t origin_x,
    int32_t origin_y,
    const StrongholdMapViewport *viewport,
    const StrongholdMapTileUv *tile_uvs,
    size_t tile_uv_count,
    StrongholdMapMeshVertex *vertices,
    size_t vertex_capacity,
    uint32_t *indices,
    size_t index_capacity,
    StrongholdMapMeshResult *result);

#endif
