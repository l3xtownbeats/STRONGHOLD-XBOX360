#ifndef STRONGHOLD_MAP_GM1_SCENE_STORE_H
#define STRONGHOLD_MAP_GM1_SCENE_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_gm1_scene.h"

enum {
    STRONGHOLD_MAP_GM1_SCENE_STORE_MAX_PARTS =
        STRONGHOLD_MAP_SERIALIZED_TILE_COUNT
};

/*
 * Single-thread-owned persistent scene storage. Borrowed views are invalidated
 * by the next successful replace or clear. A store must be zero-initialised.
 * Records hold validated MAP-lattice coordinates/source rectangles only.
 */
typedef struct {
    StrongholdMapGm1ScenePart *parts;
    size_t count;
    uint64_t revision;
    bool ready;
} StrongholdMapGm1SceneStore;

bool stronghold_map_gm1_scene_store_replace(
    StrongholdMapGm1SceneStore *store,
    const StrongholdMapGm1PlacedPart *placed,
    size_t placed_count);
void stronghold_map_gm1_scene_store_clear(
    StrongholdMapGm1SceneStore *store);
bool stronghold_map_gm1_scene_store_view(
    const StrongholdMapGm1SceneStore *store,
    const StrongholdMapGm1ScenePart **parts,
    size_t *count,
    uint64_t *revision);

#endif
