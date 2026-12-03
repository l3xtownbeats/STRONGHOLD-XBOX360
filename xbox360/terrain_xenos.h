#ifndef STRONGHOLD_TERRAIN_XENOS_H
#define STRONGHOLD_TERRAIN_XENOS_H

#include <stdbool.h>
#include <stddef.h>

#include "terrain_mesh.h"

typedef struct {
    float x;
    float y;
    float z;
    float u;
    float v;
} StrongholdXenosTerrainVertex;

/* Layout: FLOAT3 position at byte 0, FLOAT2 texcoord at byte 12; 20 bytes. */
bool stronghold_terrain_pack_xenos_vertices(
    const StrongholdTerrainVertex *source,
    size_t source_count,
    StrongholdXenosTerrainVertex *destination,
    size_t destination_capacity);

#endif
