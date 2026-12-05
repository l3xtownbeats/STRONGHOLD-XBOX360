#include "map_gm1_terrain_atlas.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gm1_decode.h"

static void write_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void write_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint8_t *make_gm1(
    StrongholdMapGm1Resource resource,
    size_t *file_size)
{
    StrongholdMapGm1ResourceInfo descriptor = { 0 };
    assert(stronghold_map_gm1_get_resource_info(resource, &descriptor));
    const uint32_t count = descriptor.record_count;
    const uint32_t type = descriptor.gm1_type;
    const uint32_t entry_bytes = type == 3u ? 512u : 960u;
    const size_t offsets = 88u + 5120u;
    const size_t sizes = offsets + (size_t)count * 4u;
    const size_t headers = sizes + (size_t)count * 4u;
    const size_t data = headers + (size_t)count * 16u;
    assert(count != 0u && data <= SIZE_MAX - (size_t)count * entry_bytes);
    *file_size = data + (size_t)count * entry_bytes;

    uint8_t *const file = (uint8_t *)calloc(1u, *file_size);
    assert(file != NULL);
    write_u32(file + 12u, count);
    write_u32(file + 20u, type);

    for (uint32_t i = 0u; i < count; ++i) {
        write_u32(file + offsets + (size_t)i * 4u, i * entry_bytes);
        write_u32(file + sizes + (size_t)i * 4u, entry_bytes);
        uint8_t *const header = file + headers + (size_t)i * 16u;
        write_u16(header, 30u);
        write_u16(header + 2u, type == 3u ? 16u : 23u);
        header[8] = 0u;
        header[9] = type == 3u ? 1u : 0u;

        uint8_t *const entry = file + data + (size_t)i * entry_bytes;
        if (type == 3u) {
            /* RGB555 white in every diamond source pixel. */
            for (uint32_t p = 0u; p < 256u; ++p)
                write_u16(entry + (size_t)p * 2u, 0x7FFFu);
        } else {
            /* Type-5 data omits the first seven transparent canvas rows. */
            for (uint32_t p = 0u; p < 30u * 16u; ++p)
                write_u16(entry + (size_t)p * 2u, 0xFFFFu);
        }
    }
    return file;
}

int main(void)
{
    uint8_t *files[STRONGHOLD_MAP_GM1_RESOURCE_COUNT] = { 0 };
    size_t sizes[STRONGHOLD_MAP_GM1_RESOURCE_COUNT] = { 0 };
    const size_t total = STRONGHOLD_MAP_GM1_RESOURCE_COUNT;
    for (size_t i = 0u; i < total; ++i) {
        files[i] = make_gm1((StrongholdMapGm1Resource)i, &sizes[i]);
    }

    const uint8_t *const resources[STRONGHOLD_MAP_GM1_RESOURCE_COUNT] = {
        files[0], files[1], files[2], files[3], files[4], files[5]
    };
    StrongholdMapGm1TerrainAtlas atlas = { 0 };
    assert(stronghold_map_gm1_terrain_atlas_build(
        resources, sizes, &atlas));
    assert(atlas.width == 960u);
    assert(atlas.height == 1472u);
    assert(atlas.rgba_bytes == (size_t)960u * 1472u * 4u);
    assert(atlas.uv_count == 7247u);
    assert(atlas.type3_tile_records == 2919u);
    assert(atlas.type5_overlay_records == 561u);

    /* Slot zero is transparent; first Type-3 record starts at slot one. */
    assert(atlas.rgba[3] == 0u);
    const StrongholdMapTileUv land8 = atlas.uv_by_global_record[0u];
    assert(land8.u0 > 0.0f && land8.u1 > land8.u0);
    assert(land8.v0 == 0.0f);
    assert(land8.u0 == (float)30u / 960.0f);
    const StrongholdMapTileUv chevrons = atlas.uv_by_global_record[512u];
    assert(chevrons.u0 == 0.0f && chevrons.v0 == 0.0f);
    assert(chevrons.u1 == (float)30u / 960.0f);
    const StrongholdMapTileUv sea8 = atlas.uv_by_global_record[1024u];
    assert(sea8.u0 == land8.u0);
    assert(atlas.uv_by_global_record[7246u].u0 > 0.0f);

    /* First copied white RGB555 diamond contains opaque white pixels. */
    const size_t first_tile_center =
        ((size_t)8u * atlas.width + 30u + 15u) * 4u;
    assert(atlas.rgba[first_tile_center + 0u] == 248u);
    assert(atlas.rgba[first_tile_center + 1u] == 248u);
    assert(atlas.rgba[first_tile_center + 2u] == 248u);
    assert(atlas.rgba[first_tile_center + 3u] == 255u);

    stronghold_map_gm1_terrain_atlas_free(&atlas);
    assert(atlas.rgba == NULL && atlas.uv_by_global_record == NULL);
    for (size_t i = 0u; i < total; ++i)
        free(files[i]);

    puts("map_gm1_terrain_atlas: PASS");
    return 0;
}
