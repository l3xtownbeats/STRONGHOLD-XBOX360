#include "fatx_path_map.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static void test_cp1251_round_trip_and_file_sizes(void)
{
    static const char table[] =
        "# CP1251 logical path<TAB>ASCII FATX path<TAB>size_bytes\n"
        "maps/\xD1\xF2\xE5\xED\xE0 \xEA \xF1\xF2\xE5\xED\xE5.map\tmaps/m00001.map\t12345\n"
        "maps/\xC2\xE0\xF0\xF2\xE1\xF3\xF0\xE3.map\tmaps/m00002.map\t23456\n"
        "gfx/\xD2\xE5\xEA\xF1\xF2\xF3\xF0\xE0.tgx\tgfx/g0001/f00001.tgx\t34567\n"
        "gfx/other.tgx\tgfx/g0002/other.tgx\t45678\n";
    const char logical[] =
        "maps/\xD1\xF2\xE5\xED\xE0 \xEA \xF1\xF2\xE5\xED\xE5.map";
    const char logical_upper[] =
        "maps/\xD1\xD2\xC5\xCD\xC0 \xCA \xD1\xD2\xC5\xCD\xC5.MAP";
    StrongholdFatxPathMap map;
    char physical[STRONGHOLD_FATX_PATH_CAPACITY];
    char restored[STRONGHOLD_FATX_PATH_CAPACITY];
    char visible_name[STRONGHOLD_FATX_PATH_CAPACITY];
    uint32_t size_bytes = 0u;
    size_t cursor = 0u;

    stronghold_fatx_path_map_init(&map);
    assert(stronghold_fatx_path_map_load_buffer(&map, table, sizeof(table) - 1u));
    assert(map.count == 4u);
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
    assert(stronghold_fatx_path_resolve(
        &map, "gm/mission1.gm1", physical, sizeof(physical)) == 0);
    assert(strcmp(physical, "gm/mission1.gm1") == 0);

    assert(!stronghold_fatx_path_map_directory_is_sharded(&map, "maps"));
    assert(stronghold_fatx_path_map_directory_is_sharded(&map, "gfx"));
    assert(stronghold_fatx_path_map_is_shard_directory(&map, "gfx", "g0001"));
    assert(stronghold_fatx_path_map_is_shard_directory(&map, "gfx", "g0002"));
    assert(!stronghold_fatx_path_map_is_shard_directory(&map, "gfx", "g0003"));
    assert(stronghold_fatx_path_map_next_direct_child(
        &map, "gfx", &cursor, visible_name, sizeof(visible_name), &size_bytes) == 1);
    assert(strcmp(visible_name, "\xD2\xE5\xEA\xF1\xF2\xF3\xF0\xE0.tgx") == 0);
    assert(size_bytes == 34567u);
    assert(stronghold_fatx_path_map_next_direct_child(
        &map, "gfx", &cursor, visible_name, sizeof(visible_name), &size_bytes) == 1);
    assert(strcmp(visible_name, "other.tgx") == 0);
    assert(size_bytes == 45678u);
    assert(stronghold_fatx_path_map_next_direct_child(
        &map, "gfx", &cursor, visible_name, sizeof(visible_name), &size_bytes) == 0);

    char too_small[4];
    assert(stronghold_fatx_path_resolve(
        &map, logical, too_small, sizeof(too_small)) == -1);
    stronghold_fatx_path_map_free(&map);
}

static void test_reject_unsafe_and_conflicting_tables(void)
{
    static const char bad_character[] =
        "maps/unsafe.map\tmaps/unsafe?name.map\t1\n";
    static const char overlong_component[] =
        "maps/unsafe.map\tmaps/this_component_is_longer_than_37_characters.map\t1\n";
    static const char traversal[] =
        "../secret.map\tmaps/m00001.map\t1\n";
    static const char duplicate_physical[] =
        "maps/a.map\tmaps/m00001.map\t1\n"
        "maps/b.map\tmaps/M00001.MAP\t2\n";
    static const char malformed_size[] =
        "maps/a.map\tmaps/m00001.map\t4294967296\n";
    static const char non_decimal_size[] =
        "maps/a.map\tmaps/m00001.map\t12x\n";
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
    assert(!stronghold_fatx_path_map_load_buffer(
        &map, malformed_size, sizeof(malformed_size) - 1u));
    assert(!stronghold_fatx_path_map_load_buffer(
        &map, non_decimal_size, sizeof(non_decimal_size) - 1u));
    assert(map.count == 0u);
    stronghold_fatx_path_map_free(&map);
}

int main(void)
{
    test_cp1251_round_trip_and_file_sizes();
    test_reject_unsafe_and_conflicting_tables();
    puts("PASS: FATX aliases preserve CP1251 paths, shard metadata and file sizes");
    return 0;
}
