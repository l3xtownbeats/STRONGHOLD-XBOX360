#include "fatx_path_map.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static void test_cp1251_round_trip(void)
{
    static const char table[] =
        "# CP1251 logical path<TAB>ASCII FATX path\n"
        "maps/\xD1\xF2\xE5\xED\xE0 \xEA \xF1\xF2\xE5\xED\xE5.map\tmaps/m00001.map\n"
        "maps/\xC2\xE0\xF0\xF2\xE1\xF3\xF0\xE3.map\tmaps/m00002.map\n"
        "gfx/long_folder/\xD2\xE5\xEA\xF1\xF2\xF3\xF0\xE0.tgx\td00001/f00001.tgx\n";
    const char logical[] =
        "maps/\xD1\xF2\xE5\xED\xE0 \xEA \xF1\xF2\xE5\xED\xE5.map";
    const char logical_upper[] =
        "maps/\xD1\xD2\xC5\xCD\xC0 \xCA \xD1\xD2\xC5\xCD\xC5.MAP";
    StrongholdFatxPathMap map;
    char physical[STRONGHOLD_FATX_PATH_CAPACITY];
    char restored[STRONGHOLD_FATX_PATH_CAPACITY];

    stronghold_fatx_path_map_init(&map);
    assert(stronghold_fatx_path_map_load_buffer(&map, table, sizeof(table) - 1u));
    assert(map.count == 3u);
    assert(stronghold_fatx_path_resolve(
        &map, logical, physical, sizeof(physical)) == 1);
    assert(strcmp(physical, "maps/m00001.map") == 0);
    assert(stronghold_fatx_path_resolve(
        &map, logical_upper, physical, sizeof(physical)) == 1);
    assert(strcmp(physical, "maps/m00001.map") == 0);
    assert(stronghold_fatx_path_to_logical(
        &map, "maps/m00002.map", restored, sizeof(restored)) == 1);
    assert(strcmp(restored,
        "maps/\xC2\xE0\xF0\xF2\xE1\xF3\xF0\xE3.map") == 0);
    assert(stronghold_fatx_path_to_logical(
        &map, "d00001/f00001.tgx", restored, sizeof(restored)) == 1);
    assert(strcmp(restored,
        "gfx/long_folder/\xD2\xE5\xEA\xF1\xF2\xF3\xF0\xE0.tgx") == 0);
    assert(stronghold_fatx_path_resolve(
        &map, "gm/mission1.gm1", physical, sizeof(physical)) == 0);
    assert(strcmp(physical, "gm/mission1.gm1") == 0);

    char too_small[4];
    assert(stronghold_fatx_path_resolve(
        &map, logical, too_small, sizeof(too_small)) == -1);
    stronghold_fatx_path_map_free(&map);
}

static void test_reject_unsafe_and_conflicting_tables(void)
{
    static const char bad_character[] =
        "maps/unsafe.map\tmaps/unsafe?name.map\n";
    static const char overlong_component[] =
        "maps/unsafe.map\tmaps/this_component_is_longer_than_37_characters.map\n";
    static const char traversal[] =
        "../secret.map\tmaps/m00001.map\n";
    static const char duplicate_physical[] =
        "maps/a.map\tmaps/m00001.map\n"
        "maps/b.map\tmaps/M00001.MAP\n";
    StrongholdFatxPathMap map;

    stronghold_fatx_path_map_init(&map);
    assert(!stronghold_fatx_path_map_load_buffer(
        &map, bad_character, sizeof(bad_character) - 1u));
    assert(map.count == 0u);
    assert(!stronghold_fatx_path_map_load_buffer(
        &map, overlong_component, sizeof(overlong_component) - 1u));
    assert(!stronghold_fatx_path_map_load_buffer(
        &map, traversal, sizeof(traversal) - 1u));
    assert(!stronghold_fatx_path_map_load_buffer(
        &map, duplicate_physical, sizeof(duplicate_physical) - 1u));
    assert(map.count == 0u);
    stronghold_fatx_path_map_free(&map);
}

int main(void)
{
    test_cp1251_round_trip();
    test_reject_unsafe_and_conflicting_tables();
    puts("PASS: FATX path aliases preserve CP1251 logical paths and validate physical names");
    return 0;
}
