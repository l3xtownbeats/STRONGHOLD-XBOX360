#include "map_gm1_scene.h"

#include <string.h>

static bool scene_part_from_placed(
    const StrongholdMapGm1PlacedPart *placed,
    StrongholdMapGm1ScenePart *scene)
{
    if (placed == NULL || scene == NULL || placed->width == 0u ||
        placed->height == 0u)
        return false;

    StrongholdMapTilePosition position;
    if (!stronghold_map_tile_position(placed->serialized_index, &position) ||
        position.tile_x != placed->tile_x ||
        position.tile_y != placed->tile_y)
        return false;

    StrongholdMapGm1ScenePart result;
    memset(&result, 0, sizeof(result));
    result.tile_x = position.tile_x;
    result.tile_y = position.tile_y;
    result.lattice_x = position.lattice_x;
    result.lattice_y = position.lattice_y;
    result.source_x = placed->local_x;
    result.source_y = placed->local_y;
    result.source_width = placed->width;
    result.source_height = placed->height;
    result.serialized_index = placed->serialized_index;
    result.collection_index = placed->collection_index;
    result.part_index = placed->part_index;
    result.image_index = placed->image_index;
    result.kind = placed->kind;
    *scene = result;
    return true;
}

bool stronghold_map_build_gm1_scene(
    const StrongholdMapGm1PlacedPart *placed,
    size_t placed_count,
    StrongholdMapGm1ScenePart *scene,
    size_t scene_capacity)
{
    if ((placed_count != 0u && (placed == NULL || scene == NULL)) ||
        scene_capacity < placed_count ||
        placed_count > SIZE_MAX / sizeof(*scene))
        return false;

    /* Full preflight: failures never leave a partially updated scene buffer. */
    uint32_t previous_index = 0u;
    for (size_t i = 0u; i < placed_count; ++i) {
        StrongholdMapGm1ScenePart candidate;
        if (!scene_part_from_placed(&placed[i], &candidate) ||
            (i != 0u && candidate.serialized_index <= previous_index))
            return false;
        previous_index = candidate.serialized_index;
    }

    for (size_t i = 0u; i < placed_count; ++i) {
        if (!scene_part_from_placed(&placed[i], &scene[i]))
            return false;
    }
    return true;
}
