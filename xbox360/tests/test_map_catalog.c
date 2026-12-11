#include "map_catalog.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void test_add_and_deterministic_order(void)
{
    StrongholdMapCatalog catalog;
    stronghold_map_catalog_init(&catalog);
    assert(stronghold_map_catalog_add(&catalog, "game:/GameData/maps/mission2.map"));
    assert(stronghold_map_catalog_add(&catalog, "game:/GameData/maps/custom_a.MAP"));
    assert(stronghold_map_catalog_add(&catalog, "game:/GameData/maps/mission1.map"));
    assert(!catalog.finalized);
    assert(stronghold_map_catalog_finalize(&catalog));
    assert(stronghold_map_catalog_count(&catalog) == 3u);
    assert(strcmp(stronghold_map_catalog_get(&catalog, 0u)->filename, "custom_a.MAP") == 0);
    assert(strcmp(stronghold_map_catalog_get(&catalog, 1u)->filename, "mission1.map") == 0);
    assert(strcmp(stronghold_map_catalog_get(&catalog, 2u)->filename, "mission2.map") == 0);
    assert(stronghold_map_catalog_find_filename(&catalog, "MISSION1.MAP") == 1u);
    assert(stronghold_map_catalog_find_filename(&catalog, "absent.map") == UINT32_MAX);
}

static void test_reject_bad_paths_and_duplicates(void)
{
    StrongholdMapCatalog catalog;
    stronghold_map_catalog_init(&catalog);
    assert(!stronghold_map_catalog_add(&catalog, "game:/GameData/maps/../secret.map"));
    assert(!stronghold_map_catalog_add(&catalog, "game:/GameData/maps/sub/mission1.map"));
    assert(!stronghold_map_catalog_add(&catalog, "game:/GameData/maps/readme.txt"));
    assert(!stronghold_map_catalog_add(&catalog, "game:/GameData/gm/mission1.map"));
    assert(!stronghold_map_catalog_add(&catalog, "game:/GameData/maps/"));
    assert(stronghold_map_catalog_add(&catalog, "game:/GameData/maps/mission1.map"));
    assert(!stronghold_map_catalog_add(&catalog, "game:/GameData/maps/Mission1.MAP"));
    assert(stronghold_map_catalog_finalize(&catalog));
}

static void test_capacity_and_finalization_contract(void)
{
    StrongholdMapCatalog catalog;
    char path[STRONGHOLD_MAP_CATALOG_PATH_BYTES];
    stronghold_map_catalog_init(&catalog);
    for (uint32_t i = 0u; i < STRONGHOLD_MAP_CATALOG_MAX_MAPS; ++i) {
        const int written = snprintf(path, sizeof(path),
            "game:/GameData/maps/map_%03u.map", (unsigned)i);
        assert(written > 0 && (size_t)written < sizeof(path));
        assert(stronghold_map_catalog_add(&catalog, path));
    }
    assert(!stronghold_map_catalog_add(&catalog, "game:/GameData/maps/overflow.map"));
    assert(stronghold_map_catalog_finalize(&catalog));
    assert(!stronghold_map_catalog_add(&catalog, "game:/GameData/maps/late.map"));
    assert(stronghold_map_catalog_count(&catalog) == STRONGHOLD_MAP_CATALOG_MAX_MAPS);
}

int main(void)
{
    test_add_and_deterministic_order();
    test_reject_bad_paths_and_duplicates();
    test_capacity_and_finalization_contract();
    puts("PASS: HD map catalogue enumerates bounded, unique, deterministic map paths");
    return 0;
}
