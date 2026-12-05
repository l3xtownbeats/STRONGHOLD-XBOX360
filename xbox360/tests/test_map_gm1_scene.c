#include "map_gm1_scene.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


static void test_complete_serialized_map(void)
{
    const size_t count = STRONGHOLD_MAP_SERIALIZED_TILE_COUNT;
    StrongholdMapGm1PlacedPart *placed =
        (StrongholdMapGm1PlacedPart *)calloc(count, sizeof(*placed));
    StrongholdMapGm1ScenePart *scene =
        (StrongholdMapGm1ScenePart *)calloc(count, sizeof(*scene));
    assert(placed != NULL && scene != NULL);

    for (uint32_t i = 0u; i < (uint32_t)count; ++i) {
        StrongholdMapTilePosition position;
        assert(stronghold_map_tile_position(i, &position));
        placed[i].tile_x = position.tile_x;
        placed[i].tile_y = position.tile_y;
        placed[i].serialized_index = i;
        placed[i].local_x = i % 31u;
        placed[i].local_y = i % 17u;
        placed[i].width = 30u;
        placed[i].height = 16u;
        placed[i].kind = STRONGHOLD_GM1_BINDING_IMAGE;
        placed[i].image_index = i;
    }

    assert(stronghold_map_build_gm1_scene(placed, count, scene, count));
    for (uint32_t i = 0u; i < (uint32_t)count; ++i) {
        StrongholdMapTilePosition position;
        assert(stronghold_map_tile_position(i, &position));
        assert(scene[i].serialized_index == i);
        assert(scene[i].tile_x == position.tile_x);
        assert(scene[i].tile_y == position.tile_y);
        assert(scene[i].lattice_x == position.lattice_x);
        assert(scene[i].lattice_y == position.lattice_y);
        assert(scene[i].image_index == i);
    }

    free(scene);
    free(placed);
}

int main(void)
{
    test_complete_serialized_map();
    StrongholdMapGm1PlacedPart placed[3] = { 0 };
    StrongholdMapGm1ScenePart scene[3];
    memset(scene, 0xA5, sizeof(scene));

    for (uint32_t i = 0u; i < 3u; ++i) {
        StrongholdMapTilePosition position;
        assert(stronghold_map_tile_position(i, &position));
        placed[i].tile_x = position.tile_x;
        placed[i].tile_y = position.tile_y;
        placed[i].serialized_index = i;
        placed[i].local_x = 4u + i;
        placed[i].local_y = 8u + i;
        placed[i].width = 30u;
        placed[i].height = 16u;
        placed[i].kind = STRONGHOLD_GM1_BINDING_TILE_COLLECTION_PART;
        placed[i].collection_index = 2u;
        placed[i].part_index = i;
    }

    assert(stronghold_map_build_gm1_scene(placed, 3u, scene, 3u));
    for (uint32_t i = 0u; i < 3u; ++i) {
        StrongholdMapTilePosition position;
        assert(stronghold_map_tile_position(i, &position));
        assert(scene[i].lattice_x == position.lattice_x);
        assert(scene[i].lattice_y == position.lattice_y);
        assert(scene[i].serialized_index == i);
        assert(scene[i].source_x == 4u + i);
        assert(scene[i].source_width == 30u && scene[i].source_height == 16u);
    }

    StrongholdMapGm1ScenePart before[3];
    memcpy(before, scene, sizeof(scene));
    placed[1].serialized_index = placed[0].serialized_index;
    assert(!stronghold_map_build_gm1_scene(placed, 3u, scene, 3u));
    assert(memcmp(before, scene, sizeof(scene)) == 0);

    placed[1].serialized_index = 1u;
    placed[2].tile_x = 0u; /* Mismatched tile anchor for serialized index 2. */
    assert(!stronghold_map_build_gm1_scene(placed, 3u, scene, 3u));
    assert(memcmp(before, scene, sizeof(scene)) == 0);

    assert(!stronghold_map_build_gm1_scene(placed, 3u, scene, 2u));
    assert(stronghold_map_build_gm1_scene(NULL, 0u, NULL, 0u));

    puts("PASS: GM1 scene records preserve audited MAP lattice and painter order");
    return 0;
}
