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

static void test_cp1251_cyrillic_map_names(void)
{
    /* CP1251 bytes match the existing Xbox ANSI path adapter. */
    static const char russian_path[] =
        "game:/GameData/maps/\\xD1\\xF2\\xE5\\xED\\xE0 \\xEA "
        "\\xF1\\xF2\\xE5\\xED\\xE5.map";
    static const char russian_upper_path[] =
        "game:/GameData/maps/\\xD1\\xD2\\xC5\\xCD\\xC0 \\xCA "
        "\\xD1\\xD2\\xC5\\xCD\\xC5.MAP";
    static const char wartburg_path[] =
        "game:/GameData/maps/\\xC2\\xE0\\xF0\\xF2\\xE1\\xF3\\xF0\\xE3.map";
    static const char unsupported_path[] =
        "game:/GameData/maps/\\x98.map";

    StrongholdMapCatalog catalog;
    stronghold_map_catalog_init(&catalog);
    assert(stronghold_map_catalog_add(&catalog, russian_path));
    assert(!stronghold_map_catalog_add(&catalog, russian_upper_path));
    assert(stronghold_map_catalog_add(&catalog, wartburg_path));
    assert(!stronghold_map_catalog_add(&catalog, unsupported_path));
    assert(stronghold_map_catalog_finalize(&catalog));
    assert(stronghold_map_catalog_count(&catalog) == 2u);
    assert(stronghold_map_catalog_find_filename(
        &catalog, russian_upper_path + sizeof("game:/GameData/maps/") - 1u) != UINT32_MAX);
    assert(stronghold_map_catalog_find_filename(
        &catalog, wartburg_path + sizeof("game:/GameData/maps/") - 1u) != UINT32_MAX);

    char display_name[STRONGHOLD_MAP_CATALOG_NAME_BYTES * 2u];
    assert(stronghold_map_catalog_filename_utf8(
        russian_path + sizeof("game:/GameData/maps/") - 1u,
        display_name, sizeof(display_name)));
    assert(strcmp(display_name, "Стена к стене.map") == 0);
    assert(stronghold_map_catalog_filename_utf8(
        wartburg_path + sizeof("game:/GameData/maps/") - 1u,
        display_name, sizeof(display_name)));
    assert(strcmp(display_name, "Вартбург.map") == 0);

    char too_small[4];
    assert(!stronghold_map_catalog_filename_utf8(
        russian_path + sizeof("game:/GameData/maps/") - 1u,
        too_small, sizeof(too_small)));
    assert(too_small[0] == '\\0');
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
    test_cp1251_cyrillic_map_names();
    test_capacity_and_finalization_contract();
    puts("PASS: HD map catalogue enumerates bounded, unique, deterministic map paths");
    return 0;
}
