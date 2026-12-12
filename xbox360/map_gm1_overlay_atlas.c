#include "map_gm1_overlay_atlas.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t page;
    uint32_t x;
    uint32_t y;
    uint32_t row_height;
} Placement;

static void copy_extruded(
    uint8_t *dst,
    uint32_t dst_width,
    uint32_t x,
    uint32_t y,
    const StrongholdGm1OverlayImage *image)
{
    for (uint32_t py = 0u; py < image->height + 2u; ++py) {
        const uint32_t src_y = py == 0u ? 0u :
            (py > image->height ? image->height - 1u : py - 1u);
        for (uint32_t px = 0u; px < image->width + 2u; ++px) {
            const uint32_t src_x = px == 0u ? 0u :
                (px > image->width ? image->width - 1u : px - 1u);
            const size_t dst_offset =
                ((size_t)(y + py) * (size_t)dst_width + (size_t)(x + px)) * 4u;
            const size_t src_offset =
                ((size_t)src_y * (size_t)image->width + (size_t)src_x) * 4u;
            memcpy(dst + dst_offset, image->rgba + src_offset, 4u);
        }
    }
}

void stronghold_gm1_overlay_atlas_free(StrongholdGm1OverlayAtlas *atlas)
{
    if (atlas == NULL)
        return;

    if (atlas->pages != NULL) {
        for (uint32_t i = 0u; i < atlas->page_count; ++i)
            free(atlas->pages[i].rgba);
    }
    free(atlas->pages);
    free(atlas->regions);
    memset(atlas, 0, sizeof(*atlas));
}

bool stronghold_gm1_overlay_atlas_build(
    const StrongholdGm1OverlayImage *images,
    size_t image_count,
    uint32_t page_width,
    uint32_t page_height,
    StrongholdGm1OverlayAtlas *out)
{
    if (out == NULL)
        return false;
    memset(out, 0, sizeof(*out));

    if (images == NULL || image_count == 0u ||
        page_width < 3u || page_height < 3u ||
        page_width > 8192u || page_height > 8192u)
        return false;

    if ((size_t)page_width > SIZE_MAX / 4u / (size_t)page_height ||
        image_count > SIZE_MAX / sizeof(StrongholdGm1OverlayRegion) ||
        image_count > SIZE_MAX / sizeof(Placement))
        return false;

    const size_t page_bytes =
        (size_t)page_width * (size_t)page_height * 4u;
    Placement *placements = (Placement *)calloc(image_count, sizeof(*placements));
    StrongholdGm1OverlayRegion *regions =
        (StrongholdGm1OverlayRegion *)calloc(image_count, sizeof(*regions));
    if (placements == NULL || regions == NULL) {
        free(placements);
        free(regions);
        return false;
    }

    uint32_t page = 0u;
    uint32_t x = 0u;
    uint32_t y = 0u;
    uint32_t row_height = 0u;

    for (size_t i = 0u; i < image_count; ++i) {
        const StrongholdGm1OverlayImage *image = &images[i];
        if (image->rgba == NULL || image->width == 0u || image->height == 0u ||
            image->width > page_width - 2u ||
            image->height > page_height - 2u)
            goto fail;

        const uint32_t packed_width = image->width + 2u;
        const uint32_t packed_height = image->height + 2u;

        if (x > page_width - packed_width) {
            x = 0u;
            if (y > UINT32_MAX - row_height)
                goto fail;
            y += row_height;
            row_height = 0u;
        }

        if (y > page_height - packed_height) {
            if (page == UINT32_MAX)
                goto fail;
            ++page;
            x = 0u;
            y = 0u;
            row_height = 0u;
        }

        placements[i] = (Placement){page, x, y, packed_height};
        x += packed_width;
        if (packed_height > row_height)
            row_height = packed_height;
    }

    if (page == UINT32_MAX)
        goto fail;

    const uint32_t page_count = page + 1u;
#if SIZE_MAX < UINT64_MAX
    if ((uint64_t)page_count >
        (uint64_t)SIZE_MAX / sizeof(StrongholdGm1OverlayPage))
        goto fail;
#endif

    StrongholdGm1OverlayPage *pages =
        (StrongholdGm1OverlayPage *)calloc(page_count, sizeof(*pages));
    if (pages == NULL)
        goto fail;

    for (uint32_t p = 0u; p < page_count; ++p) {
        pages[p].rgba = (uint8_t *)calloc(1u, page_bytes);
        if (pages[p].rgba == NULL) {
            for (uint32_t j = 0u; j < p; ++j)
                free(pages[j].rgba);
            free(pages);
            goto fail;
        }
        pages[p].width = page_width;
        pages[p].height = page_height;
        pages[p].rgba_bytes = page_bytes;
    }

    for (size_t i = 0u; i < image_count; ++i) {
        const Placement *placement = &placements[i];
        const StrongholdGm1OverlayImage *image = &images[i];
        copy_extruded(
            pages[placement->page].rgba,
            page_width,
            placement->x,
            placement->y,
            image);

        const uint32_t inner_x = placement->x + 1u;
        const uint32_t inner_y = placement->y + 1u;
        regions[i] = (StrongholdGm1OverlayRegion){
            placement->page,
            inner_x,
            inner_y,
            image->width,
            image->height,
            ((float)inner_x + 0.5f) / (float)page_width,
            ((float)inner_y + 0.5f) / (float)page_height,
            ((float)(inner_x + image->width) - 0.5f) / (float)page_width,
            ((float)(inner_y + image->height) - 0.5f) / (float)page_height
        };
    }

    free(placements);
    out->image_count = image_count;
    out->page_count = page_count;
    out->pages = pages;
    out->regions = regions;
    return true;

fail:
    free(placements);
    free(regions);
    return false;
}

bool stronghold_gm1_overlay_atlas_subregion(
    const StrongholdGm1OverlayRegion *region,
    uint32_t page_width,
    uint32_t page_height,
    uint32_t local_x,
    uint32_t local_y,
    uint32_t width,
    uint32_t height,
    StrongholdGm1OverlayRegion *out)
{
    if (region == NULL || out == NULL ||
        page_width == 0u || page_height == 0u ||
        region->width == 0u || region->height == 0u ||
        width == 0u || height == 0u ||
        local_x > region->width || local_y > region->height ||
        width > region->width - local_x ||
        height > region->height - local_y ||
        region->x > page_width || region->y > page_height ||
        region->width > page_width - region->x ||
        region->height > page_height - region->y)
        return false;

    const uint32_t x = region->x + local_x;
    const uint32_t y = region->y + local_y;
    *out = (StrongholdGm1OverlayRegion){
        .page_index = region->page_index,
        .x = x,
        .y = y,
        .width = width,
        .height = height,
        .u0 = ((float)x + 0.5f) / (float)page_width,
        .v0 = ((float)y + 0.5f) / (float)page_height,
        .u1 = ((float)(x + width) - 0.5f) / (float)page_width,
        .v1 = ((float)(y + height) - 0.5f) / (float)page_height
    };
    return true;
}
