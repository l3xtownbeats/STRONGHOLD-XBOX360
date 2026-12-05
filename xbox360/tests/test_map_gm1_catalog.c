#include "map_gm1_catalog.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint8_t *make_gm1(
    StrongholdMapGm1Resource resource,
    size_t *file_size_out,
    bool malformed_group)
{
    StrongholdMapGm1ResourceInfo descriptor = { 0 };
    assert(stronghold_map_gm1_get_resource_info(resource, &descriptor));
    const uint32_t count = descriptor.record_count;
    const size_t offsets = 88u + 5120u;
    const size_t sizes = offsets + (size_t)count * 4u;
    const size_t headers = sizes + (size_t)count * 4u;
    const size_t data = headers + (size_t)count * 16u;
    const uint32_t payload_bytes = descriptor.gm1_type == 3u ? 512u : 960u;
    const size_t file_size = data + (size_t)count * payload_bytes;
    uint8_t *file = (uint8_t *)calloc(1u, file_size);
    assert(file != NULL);

    put_u32(file + 12u, count);
    put_u32(file + 20u, descriptor.gm1_type);
    for (uint32_t i = 0u; i < count; ++i) {
        put_u32(file + offsets + (size_t)i * 4u, i * payload_bytes);
        put_u32(file + sizes + (size_t)i * 4u, payload_bytes);
        uint8_t *h = file + headers + (size_t)i * 16u;
        put_u16(h + 0u, 30u);
        put_u16(h + 2u, descriptor.gm1_type == 3u ? 16u : 23u);
        put_u16(h + 4u, 0u);
        put_u16(h + 6u, 0u);
        if (descriptor.gm1_type == 3u)
            h[9] = 1u;
    }

    if (descriptor.gm1_type == 3u && resource == STRONGHOLD_MAP_GM1_SEA8) {
        uint8_t *h0 = file + headers + 100u * 16u;
        uint8_t *h1 = file + headers + 101u * 16u;
        h0[8] = 0u; h0[9] = 2u;
        h1[8] = malformed_group ? 0u : 1u; h1[9] = 2u;
    }
    if (descriptor.gm1_type == 3u && resource == STRONGHOLD_MAP_GM1_GOODS) {
        uint8_t *h0 = file + headers + 2u * 16u;
        uint8_t *h1 = file + headers + 3u * 16u;
        h0[8] = 0u; h0[9] = 2u;
        h1[8] = 1u; h1[9] = 2u;
    }

    *file_size_out = file_size;
    return file;
}

int main(void)
{
    StrongholdMapGm1Catalog catalog = { 0 };
    for (uint32_t i = 0u; i < STRONGHOLD_MAP_GM1_RESOURCE_COUNT; ++i) {
        size_t size = 0u;
        uint8_t *file = make_gm1((StrongholdMapGm1Resource)i, &size, false);
        assert(stronghold_map_gm1_catalog_add_resource(
            &catalog, (StrongholdMapGm1Resource)i, file, size));
        free(file);
    }
    assert(stronghold_map_gm1_catalog_is_complete(&catalog));
    assert(catalog.loaded_count == STRONGHOLD_MAP_GM1_RESOURCE_COUNT);

    StrongholdMapGm1ResourceBank banks[STRONGHOLD_MAP_GM1_RESOURCE_COUNT] = { 0 };
    assert(stronghold_map_gm1_catalog_get_resource_banks(&catalog, banks));
    assert(banks[STRONGHOLD_MAP_GM1_LAND8].data_type == 3u);
    assert(banks[STRONGHOLD_MAP_GM1_LAND8].collection_count == 512u);
    assert(banks[STRONGHOLD_MAP_GM1_CHEVRONS].data_type == 5u);
    assert(banks[STRONGHOLD_MAP_GM1_CHEVRONS].collection_count == 0u);
    assert(banks[STRONGHOLD_MAP_GM1_SEA8].collection_count == 1059u);
    assert(banks[STRONGHOLD_MAP_GM1_SEA8].collections[100].first_entry == 100u);
    assert(banks[STRONGHOLD_MAP_GM1_SEA8].collections[100].part_count == 2u);
    assert(banks[STRONGHOLD_MAP_GM1_SEA8].collections[100].width == 30u);
    assert(banks[STRONGHOLD_MAP_GM1_SEA8].collections[100].height == 16u);
    StrongholdMapGm1ResolvedRecord resolved = { 0 };
    assert(stronghold_map_gm1_catalog_resolve(&catalog, 0u, &resolved));
    assert(resolved.resource == STRONGHOLD_MAP_GM1_LAND8);
    assert(resolved.local_record == 0u);
    assert(resolved.entry.data_type == 3u);
    assert(resolved.collection_first_entry == 0u);
    assert(resolved.collection_part == 0u);
    assert(resolved.collection_part_count == 1u);

    assert(stronghold_map_gm1_catalog_resolve(&catalog, 512u, &resolved));
    assert(resolved.resource == STRONGHOLD_MAP_GM1_CHEVRONS);
    assert(resolved.entry.data_type == 5u);
    assert(resolved.entry.height == 23u);
    assert(resolved.collection_part_count == 1u);

    assert(stronghold_map_gm1_catalog_resolve(&catalog, 1125u, &resolved));
    assert(resolved.resource == STRONGHOLD_MAP_GM1_SEA8);
    assert(resolved.local_record == 101u);
    assert(resolved.collection_first_entry == 100u);
    assert(resolved.collection_part == 1u);
    assert(resolved.collection_part_count == 2u);

    assert(stronghold_map_gm1_catalog_resolve(&catalog, 6218u, &resolved));
    assert(resolved.resource == STRONGHOLD_MAP_GM1_GOODS);
    assert(resolved.local_record == 3u);
    assert(resolved.collection_first_entry == 2u);
    assert(resolved.collection_part == 1u);
    assert(resolved.collection_part_count == 2u);

    assert(!stronghold_map_gm1_catalog_resolve(&catalog, 2084u, &resolved));
    assert(!stronghold_map_gm1_catalog_resolve(&catalog, 5766u, &resolved));
    assert(!stronghold_map_gm1_catalog_resolve(&catalog, 7247u, &resolved));

    const StrongholdMapGm1DrawCommand commands[] = {
        { 0u, 199u, 0u, 0u, STRONGHOLD_MAP_GM1_LAND8, 0u },
        { 1u, 199u, 512u, 0u, STRONGHOLD_MAP_GM1_CHEVRONS, 1u },
        { 2u, 199u, 1125u, 101u, STRONGHOLD_MAP_GM1_SEA8, 2u },
        { 3u, 199u, 6218u, 3u, STRONGHOLD_MAP_GM1_GOODS, 3u }
    };
    StrongholdMapGm1CatalogStats stats = { 0 };
    assert(stronghold_map_gm1_catalog_analyze_draw_list(
        &catalog, commands, sizeof(commands) / sizeof(commands[0]), &stats));
    assert(stats.resolved_references == 4u);
    assert(stats.type3_references == 3u);
    assert(stats.type5_references == 1u);
    assert(stats.multipart_part_references == 2u);
    assert(stats.unique_local_records[STRONGHOLD_MAP_GM1_SEA8] == 1u);
    assert(stats.referenced_collections[STRONGHOLD_MAP_GM1_SEA8] == 1u);
    assert(stats.referenced_collections[STRONGHOLD_MAP_GM1_GOODS] == 1u);

    StrongholdMapGm1DrawCommand mismatch = commands[0];
    mismatch.local_record = 1u;
    assert(!stronghold_map_gm1_catalog_analyze_draw_list(
        &catalog, &mismatch, 1u, &stats));
    assert(stats.resolved_references == 0u);

    stronghold_map_gm1_catalog_free(&catalog);
    assert(!stronghold_map_gm1_catalog_is_complete(&catalog));

    /* A broken part sequence must be rejected transactionally. */
    size_t size = 0u;
    uint8_t *bad = make_gm1(STRONGHOLD_MAP_GM1_SEA8, &size, true);
    StrongholdMapGm1Catalog invalid = { 0 };
    assert(!stronghold_map_gm1_catalog_add_resource(
        &invalid, STRONGHOLD_MAP_GM1_SEA8, bad, size));
    assert(invalid.loaded_count == 0u);
    assert(!invalid.resources[STRONGHOLD_MAP_GM1_SEA8].loaded);
    stronghold_map_gm1_catalog_free(&invalid);
    free(bad);

    puts("PASS: real GM1 descriptor lookup, type and multipart metadata catalog");
    return 0;
}
