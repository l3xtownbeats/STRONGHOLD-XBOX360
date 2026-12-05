#include "map_gm1_terrain_atlas.h"

#include <stdlib.h>
#include <string.h>

#include "gm1_decode.h"

static bool atlas_dimensions(
    uint32_t tile_records,
    uint32_t *width,
    uint32_t *height,
    size_t *rgba_bytes)
{
    if (width == NULL || height == NULL || rgba_bytes == NULL ||
        tile_records == UINT32_MAX)
        return false;
    const uint32_t slots = tile_records + 1u; /* slot zero is transparent */
    const uint32_t rows =
        (slots + STRONGHOLD_MAP_GM1_ATLAS_COLUMNS - 1u) /
        STRONGHOLD_MAP_GM1_ATLAS_COLUMNS;
    const uint64_t w =
        (uint64_t)STRONGHOLD_MAP_GM1_ATLAS_COLUMNS *
        STRONGHOLD_MAP_GM1_ATLAS_TILE_WIDTH;
    const uint64_t h = (uint64_t)rows * STRONGHOLD_MAP_GM1_ATLAS_TILE_HEIGHT;
    const uint64_t bytes = w * h * 4u;
    if (w == 0u || h == 0u || w > UINT32_MAX || h > UINT32_MAX ||
        bytes > SIZE_MAX)
        return false;
    *width = (uint32_t)w;
    *height = (uint32_t)h;
    *rgba_bytes = (size_t)bytes;
    return true;
}

static bool set_record_uv(
    StrongholdMapGm1TerrainAtlas *atlas,
    uint32_t global_record,
    uint32_t slot)
{
    if (atlas == NULL || atlas->rgba == NULL ||
        atlas->uv_by_global_record == NULL ||
        global_record >= atlas->uv_count)
        return false;
    const uint32_t column = slot % STRONGHOLD_MAP_GM1_ATLAS_COLUMNS;
    const uint32_t row = slot / STRONGHOLD_MAP_GM1_ATLAS_COLUMNS;
    const uint32_t x = column * STRONGHOLD_MAP_GM1_ATLAS_TILE_WIDTH;
    const uint32_t y = row * STRONGHOLD_MAP_GM1_ATLAS_TILE_HEIGHT;
    if (x > atlas->width - STRONGHOLD_MAP_GM1_ATLAS_TILE_WIDTH ||
        y > atlas->height - STRONGHOLD_MAP_GM1_ATLAS_TILE_HEIGHT)
        return false;
    atlas->uv_by_global_record[global_record] = (StrongholdMapTileUv){
        (float)x / (float)atlas->width,
        (float)y / (float)atlas->height,
        (float)(x + STRONGHOLD_MAP_GM1_ATLAS_TILE_WIDTH) / (float)atlas->width,
        (float)(y + STRONGHOLD_MAP_GM1_ATLAS_TILE_HEIGHT) / (float)atlas->height
    };
    return true;
}

static void copy_tile(
    uint8_t *destination,
    uint32_t atlas_width,
    uint32_t slot,
    const uint8_t *tile_rgba)
{
    const uint32_t column = slot % STRONGHOLD_MAP_GM1_ATLAS_COLUMNS;
    const uint32_t row = slot / STRONGHOLD_MAP_GM1_ATLAS_COLUMNS;
    const uint32_t x = column * STRONGHOLD_MAP_GM1_ATLAS_TILE_WIDTH;
    const uint32_t y = row * STRONGHOLD_MAP_GM1_ATLAS_TILE_HEIGHT;
    const size_t row_bytes = STRONGHOLD_MAP_GM1_ATLAS_TILE_WIDTH * 4u;
    for (uint32_t line = 0u; line < STRONGHOLD_MAP_GM1_ATLAS_TILE_HEIGHT; ++line) {
        const size_t destination_offset =
            ((size_t)(y + line) * atlas_width + x) * 4u;
        const size_t source_offset = (size_t)line * row_bytes;
        memcpy(destination + destination_offset,
               tile_rgba + source_offset, row_bytes);
    }
}

bool stronghold_map_gm1_terrain_atlas_build(
    const uint8_t *const resource_files[STRONGHOLD_MAP_GM1_RESOURCE_COUNT],
    const size_t resource_sizes[STRONGHOLD_MAP_GM1_RESOURCE_COUNT],
    StrongholdMapGm1TerrainAtlas *atlas)
{
    if (atlas == NULL)
        return false;
    memset(atlas, 0, sizeof(*atlas));
    if (resource_files == NULL || resource_sizes == NULL)
        return false;

    uint32_t type3_records = 0u;
    uint32_t type5_records = 0u;
    uint32_t uv_count = 0u;
    for (uint32_t resource = 0u;
         resource < (uint32_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT;
         ++resource) {
        StrongholdMapGm1ResourceInfo descriptor = { 0 };
        StrongholdGm1EntryInfo first = { 0 };
        if (resource_files[resource] == NULL ||
            !stronghold_map_gm1_get_resource_info(
                (StrongholdMapGm1Resource)resource, &descriptor) ||
            !stronghold_gm1_get_entry_info(
                resource_files[resource], resource_sizes[resource], 0u, &first) ||
            first.entry_count != descriptor.record_count ||
            first.data_type != descriptor.gm1_type ||
            descriptor.global_last >= UINT32_MAX)
            return false;
        if (descriptor.global_last + 1u > uv_count)
            uv_count = descriptor.global_last + 1u;
        if (descriptor.gm1_type == 3u) {
            if (UINT32_MAX - type3_records < descriptor.record_count)
                return false;
            type3_records += descriptor.record_count;
        } else if (descriptor.gm1_type == 5u) {
            if (UINT32_MAX - type5_records < descriptor.record_count)
                return false;
            type5_records += descriptor.record_count;
        } else {
            return false;
        }
    }
    if (type3_records == 0u || uv_count == 0u)
        return false;

    uint32_t width = 0u;
    uint32_t height = 0u;
    size_t rgba_bytes = 0u;
    if (!atlas_dimensions(type3_records, &width, &height, &rgba_bytes))
        return false;
    uint8_t *rgba = (uint8_t *)calloc(1u, rgba_bytes);
    StrongholdMapTileUv *uvs = (StrongholdMapTileUv *)calloc(
        uv_count, sizeof(*uvs));
    if (rgba == NULL || uvs == NULL) {
        free(uvs);
        free(rgba);
        return false;
    }

    StrongholdMapGm1TerrainAtlas candidate = {
        .width = width,
        .height = height,
        .rgba_bytes = rgba_bytes,
        .rgba = rgba,
        .uv_count = uv_count,
        .uv_by_global_record = uvs,
        .type3_tile_records = type3_records,
        .type5_overlay_records = type5_records
    };

    /* Every unsupported/unused global ID safely resolves to transparent slot zero. */
    for (uint32_t id = 0u; id < uv_count; ++id) {
        if (!set_record_uv(&candidate, id, 0u)) {
            stronghold_map_gm1_terrain_atlas_free(&candidate);
            return false;
        }
    }

    uint32_t next_slot = 1u;
    for (uint32_t resource = 0u;
         resource < (uint32_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT;
         ++resource) {
        StrongholdMapGm1ResourceInfo descriptor = { 0 };
        if (!stronghold_map_gm1_get_resource_info(
                (StrongholdMapGm1Resource)resource, &descriptor)) {
            stronghold_map_gm1_terrain_atlas_free(&candidate);
            return false;
        }
        const uint8_t *const file_data = resource_files[resource];
        const size_t file_size = resource_sizes[resource];

        if (descriptor.gm1_type == 3u) {
            StrongholdGm1Tileset tileset = { 0 };
            if (!stronghold_gm1_decode_tiles(file_data, file_size, &tileset) ||
                tileset.tile_count != descriptor.record_count ||
                tileset.rgba == NULL ||
                tileset.rgba_bytes !=
                    (size_t)tileset.tile_count *
                    STRONGHOLD_GM1_TILE_RGBA_BYTES) {
                stronghold_gm1_tileset_free(&tileset);
                stronghold_map_gm1_terrain_atlas_free(&candidate);
                return false;
            }
            for (uint32_t local = 0u; local < tileset.tile_count; ++local) {
                if (next_slot >= type3_records + 1u ||
                    !set_record_uv(
                        &candidate, descriptor.global_first + local, next_slot)) {
                    stronghold_gm1_tileset_free(&tileset);
                    stronghold_map_gm1_terrain_atlas_free(&candidate);
                    return false;
                }
                copy_tile(
                    candidate.rgba, candidate.width, next_slot,
                    tileset.rgba +
                        (size_t)local * STRONGHOLD_GM1_TILE_RGBA_BYTES);
                ++next_slot;
            }
            stronghold_gm1_tileset_free(&tileset);
        } else if (descriptor.gm1_type == 5u) {
            /* Validate every variable-size image before leaving it on the overlay path. */
            for (uint32_t local = 0u; local < descriptor.record_count; ++local) {
                StrongholdGm1Image image = { 0 };
                if (!stronghold_gm1_decode_image(
                        file_data, file_size, local, &image)) {
                    stronghold_gm1_image_free(&image);
                    stronghold_map_gm1_terrain_atlas_free(&candidate);
                    return false;
                }
                stronghold_gm1_image_free(&image);
            }
        } else {
            stronghold_map_gm1_terrain_atlas_free(&candidate);
            return false;
        }
    }

    if (next_slot != type3_records + 1u) {
        stronghold_map_gm1_terrain_atlas_free(&candidate);
        return false;
    }
    *atlas = candidate;
    return true;
}

void stronghold_map_gm1_terrain_atlas_free(
    StrongholdMapGm1TerrainAtlas *atlas)
{
    if (atlas == NULL)
        return;
    free(atlas->rgba);
    free(atlas->uv_by_global_record);
    memset(atlas, 0, sizeof(*atlas));
}
