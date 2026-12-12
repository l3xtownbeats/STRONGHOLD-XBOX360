#ifndef STRONGHOLD_MAP_GM1_OVERLAY_ATLAS_H
#define STRONGHOLD_MAP_GM1_OVERLAY_ATLAS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {
    uint32_t width, height;
    const uint8_t *rgba;
} StrongholdGm1OverlayImage;
typedef struct {
    uint32_t page_index, x, y, width, height;
    float u0, v0, u1, v1;
} StrongholdGm1OverlayRegion;
typedef struct {
    uint32_t width, height;
    size_t rgba_bytes;
    uint8_t *rgba;
} StrongholdGm1OverlayPage;
typedef struct {
    size_t image_count;
    uint32_t page_count;
    StrongholdGm1OverlayPage *pages;
    StrongholdGm1OverlayRegion *regions;
} StrongholdGm1OverlayAtlas;
/* Deterministic input-order shelf packing. One-pixel edge extrusion prevents
 * linear-filter bleed; UVs address texel centers. All pages have page_width x
 * page_height dimensions and are caller-independent owned allocations. */
bool stronghold_gm1_overlay_atlas_build(
    const StrongholdGm1OverlayImage *images, size_t image_count,
    uint32_t page_width, uint32_t page_height,
    StrongholdGm1OverlayAtlas *atlas);
/* Resolve a pixel-space rectangle inside a packed source image to texel-center
 * UVs. Used for individual TYPE3 multipart parts within one collection atlas
 * region; rejects empty/out-of-bounds rectangles without modifying out. */
bool stronghold_gm1_overlay_atlas_subregion(
    const StrongholdGm1OverlayRegion *region,
    uint32_t page_width, uint32_t page_height,
    uint32_t local_x, uint32_t local_y,
    uint32_t width, uint32_t height,
    StrongholdGm1OverlayRegion *out);
void stronghold_gm1_overlay_atlas_free(StrongholdGm1OverlayAtlas *atlas);
#endif
