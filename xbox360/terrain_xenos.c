#include "terrain_xenos.h"

#include <stdint.h>

_Static_assert(sizeof(StrongholdXenosTerrainVertex) == 20u,
               "Xenos terrain vertex must be 20 bytes");

bool stronghold_terrain_pack_xenos_vertices(
    const StrongholdTerrainVertex *source,
    size_t source_count,
    StrongholdXenosTerrainVertex *destination,
    size_t destination_capacity)
{
    if (source == NULL || destination == NULL ||
        source_count != STRONGHOLD_TERRAIN_VERTEX_COUNT ||
        destination_capacity < STRONGHOLD_TERRAIN_VERTEX_COUNT)
        return false;

    /*
     * Xenos vertex fetch formats are float-based here. Keep MAP decoding and
     * fixed-point CPU geometry independent, then pack once into the exact
     * FLOAT3 + FLOAT2 stream consumed by the GPU.
     */
    for (size_t i = 0u; i < STRONGHOLD_TERRAIN_VERTEX_COUNT; ++i) {
        destination[i].x = (float)source[i].x;
        destination[i].y = (float)source[i].y;
        destination[i].z = (float)source[i].z;
        destination[i].u = (float)source[i].u / 65535.0f;
        destination[i].v = (float)source[i].v / 65535.0f;
    }
    return true;
}
