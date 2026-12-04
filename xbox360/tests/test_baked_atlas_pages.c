#include "baked_atlas_pages.h"

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    bool present[STRONGHOLD_BAKED_ATLAS_MAX_PAGES + 1u];
} AtlasFixture;

static bool fixture_exists(const char *path, void *context)
{
    AtlasFixture *fixture = (AtlasFixture *)context;
    char expected[STRONGHOLD_BAKED_ATLAS_PATH_BYTES];

    for (uint32_t page = 1u;
         page <= STRONGHOLD_BAKED_ATLAS_MAX_PAGES;
         ++page) {
        if (page < STRONGHOLD_BAKED_ATLAS_MAX_PAGES) {
            assert(stronghold_baked_atlas_path(page, expected, sizeof(expected)));
        } else {
            assert(snprintf(expected, sizeof(expected),
                            "game:/data/bake/tile_land8-atlas-%03u.shbe",
                            (unsigned)page) > 0);
        }
        if (strcmp(path, expected) == 0)
            return fixture->present[page];
    }
    return false;
}

int main(void)
{
    char path[STRONGHOLD_BAKED_ATLAS_PATH_BYTES];
    assert(stronghold_baked_atlas_path(0u, path, sizeof(path)));
    assert(strcmp(path, "game:/data/bake/tile_land8-atlas.shbe") == 0);
    assert(stronghold_baked_atlas_path(1u, path, sizeof(path)));
    assert(strcmp(path, "game:/data/bake/tile_land8-atlas-001.shbe") == 0);
    assert(stronghold_baked_atlas_path(15u, path, sizeof(path)));
    assert(strcmp(path, "game:/data/bake/tile_land8-atlas-015.shbe") == 0);
    assert(!stronghold_baked_atlas_path(16u, path, sizeof(path)));
    assert(path[0] == '\0');
    assert(!stronghold_baked_atlas_path(1u, path, 4u));
    assert(path[0] == '\0');
    assert(!stronghold_baked_atlas_path(1u, NULL, sizeof(path)));
    assert(!stronghold_baked_atlas_path(1u, path, 0u));

    uint32_t count = 999u;
    AtlasFixture fixture = {0};
    assert(stronghold_baked_atlas_count_pages(fixture_exists, &fixture, &count));
    assert(count == 1u);

    fixture.present[1] = true;
    fixture.present[2] = true;
    assert(stronghold_baked_atlas_count_pages(fixture_exists, &fixture, &count));
    assert(count == 3u);

    memset(&fixture, 0, sizeof(fixture));
    for (uint32_t page = 1u; page < STRONGHOLD_BAKED_ATLAS_MAX_PAGES; ++page)
        fixture.present[page] = true;
    assert(stronghold_baked_atlas_count_pages(fixture_exists, &fixture, &count));
    assert(count == STRONGHOLD_BAKED_ATLAS_MAX_PAGES);

    memset(&fixture, 0, sizeof(fixture));
    fixture.present[STRONGHOLD_BAKED_ATLAS_MAX_PAGES] = true;
    assert(!stronghold_baked_atlas_count_pages(fixture_exists, &fixture, &count));
    assert(count == 0u);

    memset(&fixture, 0, sizeof(fixture));
    fixture.present[1] = true;
    fixture.present[3] = true;
    assert(!stronghold_baked_atlas_count_pages(fixture_exists, &fixture, &count));
    assert(count == 0u);

    assert(!stronghold_baked_atlas_count_pages(NULL, &fixture, &count));
    assert(count == 0u);
    assert(!stronghold_baked_atlas_count_pages(fixture_exists, &fixture, NULL));

    return 0;
}
