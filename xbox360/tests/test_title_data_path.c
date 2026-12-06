#include "title_data_path.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void expect_path(const char *input, const char *expected)
{
    char output[512];
    assert(stronghold_platform_normalize_title_path(
        input, output, sizeof(output)));
    assert(strcmp(output, expected) == 0);
}

int main(void)
{
    expect_path(
        "game:/data/gm/tile_land8.gm1",
        "game:\\GameData\\gm\\tile_land8.gm1");
    expect_path(
        "GAME:\\DATA\\maps\\mission1.map",
        "game:\\GameData\\maps\\mission1.map");
    expect_path(
        "game:/data",
        "game:\\GameData");
    expect_path(
        "game:/database/file.bin",
        "game:\\database\\file.bin");
    expect_path(
        "game:/GameData/gm/tile_land8.gm1",
        "game:\\GameData\\gm\\tile_land8.gm1");
    expect_path(
        "device:/storage/log.txt",
        "device:\\storage\\log.txt");
    expect_path(
        "C:/user/save.dat",
        "C:\\user\\save.dat");

    char small[12];
    assert(!stronghold_platform_normalize_title_path(
        "game:/data/maps/mission1.map", small, sizeof(small)));
    assert(!stronghold_platform_normalize_title_path(
        NULL, small, sizeof(small)));
    assert(!stronghold_platform_normalize_title_path(
        "game:/data", NULL, sizeof(small)));
    assert(!stronghold_platform_normalize_title_path(
        "", small, sizeof(small)));

    puts("PASS: title path normalization and GameData alias");
    return 0;
}
