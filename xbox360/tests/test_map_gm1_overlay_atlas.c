#include "map_gm1_overlay_atlas.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t a[4u * 3u * 4u];
    uint8_t b[4u * 3u * 4u];
    uint8_t c[4u * 3u * 4u];
    memset(a, 0x11, sizeof(a));
    memset(b, 0x22, sizeof(b));
    memset(c, 0x33, sizeof(c));

    const StrongholdGm1OverlayImage images[3] = {
        {4u, 3u, a}, {4u, 3u, b}, {4u, 3u, c}
    };
    StrongholdGm1OverlayAtlas atlas = {0};

    /* A 6x5 padded image fits twice vertically in a 10x12 page. */
    assert(stronghold_gm1_overlay_atlas_build(images, 3u, 10u, 12u, &atlas));
    assert(atlas.image_count == 3u && atlas.page_count == 2u);
    assert(atlas.regions[0].page_index == 0u);
    assert(atlas.regions[1].page_index == 0u);
    assert(atlas.regions[2].page_index == 1u);
    assert(atlas.regions[0].x == 1u && atlas.regions[0].y == 1u);
    assert(atlas.regions[0].u0 > 0.0f);
    assert(atlas.regions[0].u1 > atlas.regions[0].u0);

    /* Left/top/bottom/right gutters duplicate the edge texels. */
    assert(atlas.pages[0].rgba[((size_t)1u * 10u + 0u) * 4u] == 0x11u);
    assert(atlas.pages[0].rgba[((size_t)0u * 10u + 1u) * 4u] == 0x11u);
    assert(atlas.pages[0].rgba[((size_t)4u * 10u + 1u) * 4u] == 0x11u);
    assert(atlas.pages[0].rgba[((size_t)1u * 10u + 5u) * 4u] == 0x11u);

    /* Multipart TYPE3 part UVs address a bounded sub-rectangle of the
     * reconstructed collection without sampling adjacent atlas texels. */
    StrongholdGm1OverlayRegion part = {0};
    assert(stronghold_gm1_overlay_atlas_subregion(
        &atlas.regions[0], 10u, 12u, 1u, 1u, 2u, 1u, &part));
    assert(part.page_index == atlas.regions[0].page_index);
    assert(part.x == 2u && part.y == 2u);
    assert(part.width == 2u && part.height == 1u);
    assert(part.u0 > atlas.regions[0].u0);
    assert(part.u1 < atlas.regions[0].u1);
    const StrongholdGm1OverlayRegion unchanged = part;
    assert(!stronghold_gm1_overlay_atlas_subregion(
        &atlas.regions[0], 10u, 12u, 3u, 0u, 2u, 1u, &part));
    assert(memcmp(&part, &unchanged, sizeof(part)) == 0);
    assert(!stronghold_gm1_overlay_atlas_subregion(
        &atlas.regions[0], 10u, 12u, 0u, 0u, 0u, 1u, &part));

    stronghold_gm1_overlay_atlas_free(&atlas);
    assert(atlas.pages == NULL && atlas.regions == NULL);
    assert(!stronghold_gm1_overlay_atlas_build(images, 3u, 5u, 8u, &atlas));
    assert(atlas.pages == NULL && atlas.regions == NULL);

    puts("PASS: GM1 overlay multipage atlas");
    return 0;
}
