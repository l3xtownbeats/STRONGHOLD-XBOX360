#include "gm1_registry.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static void test_one_based_global_picture_ids(void)
{
    StrongholdGm1PictureFile files[] = {
        { "tile_null", 0u, 0u },
        { "tile_land8", 512u, 0u },
        { "tile_chevrons", 512u, 0u },
        { "tile_null", 0u, 0u },
        { "tile_sea8", 1060u, 0u }
    };
    StrongholdGm1PictureRegistry registry = { 0 };
    assert(stronghold_gm1_picture_registry_build(
        files, sizeof(files) / sizeof(files[0]), &registry));
    assert(registry.total_pictures == 2084u);
    assert(files[0].first_picture == 0u);
    assert(files[1].first_picture == 0u);
    assert(files[2].first_picture == 512u);
    assert(files[3].first_picture == 1024u);
    assert(files[4].first_picture == 1024u);

    size_t slot = 99u;
    uint32_t entry = 99u;
    assert(stronghold_gm1_picture_registry_resolve(&registry, 1u, &slot, &entry));
    assert(slot == 1u && entry == 0u);
    assert(stronghold_gm1_picture_registry_resolve(&registry, 512u, &slot, &entry));
    assert(slot == 1u && entry == 511u);
    assert(stronghold_gm1_picture_registry_resolve(&registry, 513u, &slot, &entry));
    assert(slot == 2u && entry == 0u);
    assert(stronghold_gm1_picture_registry_resolve(&registry, 1024u, &slot, &entry));
    assert(slot == 2u && entry == 511u);
    assert(stronghold_gm1_picture_registry_resolve(&registry, 1025u, &slot, &entry));
    assert(slot == 4u && entry == 0u);
    assert(stronghold_gm1_picture_registry_resolve(&registry, 2084u, &slot, &entry));
    assert(slot == 4u && entry == 1059u);
    assert(!stronghold_gm1_picture_registry_resolve(&registry, 0u, &slot, &entry));
    assert(!stronghold_gm1_picture_registry_resolve(&registry, 2085u, &slot, &entry));
    assert(slot == 0u && entry == 0u);
}

static void test_rejects_invalid_layouts(void)
{
    StrongholdGm1PictureRegistry registry = { 0 };
    StrongholdGm1PictureFile missing_name[] = { { NULL, 1u, 0u } };
    assert(!stronghold_gm1_picture_registry_build(missing_name, 1u, &registry));
    assert(registry.files == NULL && registry.total_pictures == 0u);

    StrongholdGm1PictureFile overflow[] = {
        { "first", UINT32_MAX, 0u },
        { "second", 1u, 0u }
    };
    assert(!stronghold_gm1_picture_registry_build(overflow, 2u, &registry));
    assert(registry.files == NULL && registry.total_pictures == 0u);
    assert(!stronghold_gm1_picture_registry_build(NULL, 1u, &registry));
    assert(!stronghold_gm1_picture_registry_build(missing_name, 0u, &registry));
}

int main(void)
{
    test_one_based_global_picture_ids();
    test_rejects_invalid_layouts();
    puts("PASS: GM1 cumulative picture registry, zero slots and 1-based MAP IDs");
    return 0;
}
