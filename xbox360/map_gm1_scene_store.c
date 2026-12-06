#include "map_gm1_scene_store.h"

#include <stdlib.h>

static bool store_state_valid(const StrongholdMapGm1SceneStore *store)
{
    if (store == NULL || store->count > STRONGHOLD_MAP_GM1_SCENE_STORE_MAX_PARTS)
        return false;
    if (store->count == 0u)
        return store->parts == NULL;
    return store->parts != NULL && store->ready;
}

bool stronghold_map_gm1_scene_store_replace(
    StrongholdMapGm1SceneStore *store,
    const StrongholdMapGm1PlacedPart *placed,
    size_t placed_count)
{
    if (store == NULL || (placed_count != 0u && placed == NULL) ||
        placed_count > STRONGHOLD_MAP_GM1_SCENE_STORE_MAX_PARTS ||
        placed_count > SIZE_MAX / sizeof(StrongholdMapGm1ScenePart) ||
        !store_state_valid(store) || store->revision == UINT64_MAX)
        return false;

    StrongholdMapGm1ScenePart *candidate = NULL;
    if (placed_count != 0u) {
        candidate = (StrongholdMapGm1ScenePart *)calloc(
            placed_count, sizeof(*candidate));
        if (candidate == NULL)
            return false;
        if (!stronghold_map_build_gm1_scene(
                placed, placed_count, candidate, placed_count)) {
            free(candidate);
            return false;
        }
    }

    /* Publish only a fully validated candidate; preserve the previous scene on failure. */
    StrongholdMapGm1ScenePart *const previous = store->parts;
    store->parts = candidate;
    store->count = placed_count;
    store->ready = true;
    ++store->revision;
    free(previous);
    return true;
}

void stronghold_map_gm1_scene_store_clear(
    StrongholdMapGm1SceneStore *store)
{
    if (store == NULL)
        return;
    free(store->parts);
    store->parts = NULL;
    store->count = 0u;
    store->ready = false;
    if (store->revision != UINT64_MAX)
        ++store->revision;
}

bool stronghold_map_gm1_scene_store_view(
    const StrongholdMapGm1SceneStore *store,
    const StrongholdMapGm1ScenePart **parts,
    size_t *count,
    uint64_t *revision)
{
    if (parts != NULL) *parts = NULL;
    if (count != NULL) *count = 0u;
    if (revision != NULL) *revision = 0u;
    if (!store_state_valid(store) || !store->ready ||
        parts == NULL || count == NULL || revision == NULL)
        return false;
    *parts = store->parts;
    *count = store->count;
    *revision = store->revision;
    return true;
}
