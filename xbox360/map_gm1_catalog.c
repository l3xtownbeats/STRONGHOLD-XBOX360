#include "map_gm1_catalog.h"

#include <stdlib.h>
#include <string.h>

static void free_resource(StrongholdMapGm1CatalogResource *resource)
{
    if (resource == NULL)
        return;
    free(resource->entries);
    free(resource->collection_first);
    free(resource->collection_part);
    free(resource->collection_parts);
    free(resource->collections);
    memset(resource, 0, sizeof(*resource));
}

bool stronghold_map_gm1_catalog_add_resource(
    StrongholdMapGm1Catalog *catalog,
    StrongholdMapGm1Resource resource_id,
    const uint8_t *file_data,
    size_t file_size)
{
    if (catalog == NULL || file_data == NULL ||
        (uint32_t)resource_id >= STRONGHOLD_MAP_GM1_RESOURCE_COUNT)
        return false;

    StrongholdMapGm1CatalogResource *const destination =
        &catalog->resources[(uint32_t)resource_id];
    if (destination->loaded)
        return false;

    StrongholdMapGm1ResourceInfo descriptor = { 0 };
    if (!stronghold_map_gm1_get_resource_info(resource_id, &descriptor))
        return false;

    StrongholdGm1EntryInfo first = { 0 };
    if (!stronghold_gm1_get_entry_info(file_data, file_size, 0u, &first) ||
        first.entry_count != descriptor.record_count ||
        first.data_type != descriptor.gm1_type ||
        first.entry_count > STRONGHOLD_MAP_GM1_MAX_RECORDS ||
        (descriptor.gm1_type != 3u && descriptor.gm1_type != 5u))
        return false;

    const size_t count = (size_t)first.entry_count;
    StrongholdGm1EntryInfo *entries =
        (StrongholdGm1EntryInfo *)calloc(count, sizeof(*entries));
    uint16_t *collection_first =
        (uint16_t *)calloc(count, sizeof(*collection_first));
    uint8_t *collection_part =
        (uint8_t *)calloc(count, sizeof(*collection_part));
    uint8_t *collection_parts =
        (uint8_t *)calloc(count, sizeof(*collection_parts));
    StrongholdGm1TileCollection *collections =
        descriptor.gm1_type == 3u
            ? (StrongholdGm1TileCollection *)calloc(count, sizeof(*collections))
            : NULL;
    if (entries == NULL || collection_first == NULL ||
        collection_part == NULL || collection_parts == NULL ||
        (descriptor.gm1_type == 3u && collections == NULL)) {
        free(entries);
        free(collection_first);
        free(collection_part);
        free(collection_parts);
        free(collections);
        return false;
    }

    uint16_t collection_count = 0u;
    bool valid = true;
    for (uint32_t i = 0u; i < first.entry_count; ++i) {
        if (!stronghold_gm1_get_entry_info(
                file_data, file_size, i, &entries[i]) ||
            entries[i].entry_count != first.entry_count ||
            entries[i].data_type != first.data_type) {
            valid = false;
            break;
        }
    }

    if (valid && descriptor.gm1_type == 3u) {
        uint32_t cursor = 0u;
        uint16_t groups = 0u;
        while (cursor < first.entry_count) {
            const StrongholdGm1EntryInfo *const head = &entries[cursor];
            const uint32_t parts = head->parts;
            if (head->part != 0u || parts == 0u ||
                parts > first.entry_count - cursor) {
                valid = false;
                break;
            }

            uint32_t left = UINT32_MAX;
            uint32_t top = UINT32_MAX;
            uint32_t right = 0u;
            uint32_t bottom = 0u;
            for (uint32_t part = 0u; part < parts; ++part) {
                const uint32_t index = cursor + part;
                const StrongholdGm1EntryInfo *const entry = &entries[index];
                if (entry->part != part || entry->parts != parts ||
                    entry->width == 0u || entry->height == 0u) {
                    valid = false;
                    break;
                }
                const uint32_t origin_x =
                    (uint32_t)entry->offset_x + entry->horizontal_offset;
                const uint32_t origin_y = entry->offset_y;
                const uint32_t x2 = origin_x + entry->width;
                const uint32_t y2 = origin_y + entry->height;
                if (x2 < origin_x || y2 < origin_y) {
                    valid = false;
                    break;
                }
                if (origin_x < left) left = origin_x;
                if (origin_y < top) top = origin_y;
                if (x2 > right) right = x2;
                if (y2 > bottom) bottom = y2;
                collection_first[index] = (uint16_t)cursor;
                collection_part[index] = (uint8_t)part;
                collection_parts[index] = (uint8_t)parts;
            }
            if (!valid || right <= left || bottom <= top)
                break;

            collections[groups++] = (StrongholdGm1TileCollection){
                .first_entry = cursor,
                .part_count = parts,
                .width = right - left,
                .height = bottom - top,
                .origin_x = left,
                .origin_y = top,
                .rgba_bytes = 0u,
                .rgba = NULL
            };
            cursor += parts;
        }
        if (cursor != first.entry_count)
            valid = false;
        if (valid)
            collection_count = groups;
    } else if (valid && descriptor.gm1_type == 5u) {
        for (uint32_t i = 0u; i < first.entry_count; ++i) {
            const StrongholdGm1EntryInfo *const entry = &entries[i];
            if (entry->height <= 7u || entry->part != 0u ||
                entry->parts != 0u) {
                valid = false;
                break;
            }
            const uint64_t expected_size =
                (uint64_t)entry->width * (uint64_t)(entry->height - 7u) * 2u;
            if (expected_size != entry->entry_size) {
                valid = false;
                break;
            }
            collection_first[i] = (uint16_t)i;
            collection_part[i] = 0u;
            collection_parts[i] = 1u;
        }
    }

    if (!valid) {
        free(entries);
        free(collection_first);
        free(collection_part);
        free(collection_parts);
        free(collections);
        return false;
    }

    destination->record_count = (uint16_t)first.entry_count;
    destination->gm1_type = (uint8_t)first.data_type;
    destination->entries = entries;
    destination->collection_first = collection_first;
    destination->collection_part = collection_part;
    destination->collection_parts = collection_parts;
    destination->collections = collections;
    destination->collection_count = collection_count;
    destination->loaded = true;
    ++catalog->loaded_count;
    return true;
}

bool stronghold_map_gm1_catalog_is_complete(
    const StrongholdMapGm1Catalog *catalog)
{
    if (catalog == NULL ||
        catalog->loaded_count != STRONGHOLD_MAP_GM1_RESOURCE_COUNT)
        return false;
    for (uint32_t i = 0u; i < STRONGHOLD_MAP_GM1_RESOURCE_COUNT; ++i) {
        if (!catalog->resources[i].loaded)
            return false;
    }
    return true;
}

bool stronghold_map_gm1_catalog_get_resource_banks(
    const StrongholdMapGm1Catalog *catalog,
    StrongholdMapGm1ResourceBank banks[STRONGHOLD_MAP_GM1_RESOURCE_COUNT])
{
    if (!stronghold_map_gm1_catalog_is_complete(catalog) || banks == NULL)
        return false;

    memset(banks, 0,
           sizeof(StrongholdMapGm1ResourceBank) * STRONGHOLD_MAP_GM1_RESOURCE_COUNT);
    for (uint32_t i = 0u; i < STRONGHOLD_MAP_GM1_RESOURCE_COUNT; ++i) {
        const StrongholdMapGm1CatalogResource *const resource = &catalog->resources[i];
        if (resource->record_count == 0u || resource->entries == NULL)
            return false;
        banks[i].data_type = resource->gm1_type;
        banks[i].entry_count = resource->record_count;
        if (resource->gm1_type == 3u) {
            if (resource->collection_count == 0u || resource->collections == NULL)
                return false;
            banks[i].collection_count = resource->collection_count;
            banks[i].collections = resource->collections;
        } else if (resource->gm1_type == 5u) {
            if (resource->collection_count != 0u || resource->collections != NULL)
                return false;
            banks[i].collection_count = 0u;
            banks[i].collections = NULL;
        } else {
            return false;
        }
    }
    return true;
}

bool stronghold_map_gm1_catalog_resolve(
    const StrongholdMapGm1Catalog *catalog,
    uint16_t global_record,
    StrongholdMapGm1ResolvedRecord *resolved)
{
    if (resolved == NULL)
        return false;
    memset(resolved, 0, sizeof(*resolved));

    StrongholdMapGm1Record crosswalk = { 0 };
    if (!stronghold_map_gm1_resolve_record(global_record, &crosswalk) ||
        (uint32_t)crosswalk.resource >= STRONGHOLD_MAP_GM1_RESOURCE_COUNT ||
        catalog == NULL)
        return false;

    const StrongholdMapGm1CatalogResource *const resource =
        &catalog->resources[(uint32_t)crosswalk.resource];
    if (!resource->loaded || resource->entries == NULL ||
        resource->collection_first == NULL ||
        resource->collection_part == NULL ||
        resource->collection_parts == NULL ||
        crosswalk.local_record >= resource->record_count)
        return false;

    resolved->resource = crosswalk.resource;
    resolved->global_record = global_record;
    resolved->local_record = crosswalk.local_record;
    resolved->collection_first_entry =
        resource->collection_first[crosswalk.local_record];
    resolved->collection_part =
        resource->collection_part[crosswalk.local_record];
    resolved->collection_part_count =
        resource->collection_parts[crosswalk.local_record];
    resolved->entry = resource->entries[crosswalk.local_record];
    return resolved->collection_part_count != 0u;
}

bool stronghold_map_gm1_catalog_analyze_draw_list(
    const StrongholdMapGm1Catalog *catalog,
    const StrongholdMapGm1DrawCommand *commands,
    size_t command_count,
    StrongholdMapGm1CatalogStats *stats)
{
    if (stats == NULL)
        return false;
    memset(stats, 0, sizeof(*stats));

    if (!stronghold_map_gm1_catalog_is_complete(catalog) ||
        (command_count != 0u && commands == NULL))
        return false;

    const size_t seen_bytes =
        (size_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT *
        (size_t)STRONGHOLD_MAP_GM1_MAX_RECORDS;
    if (seen_bytes > SIZE_MAX / 2u)
        return false;
    /* This scratch space is bounded (~24 KiB) and kept off the Xenon stack. */
    uint8_t *const seen = (uint8_t *)calloc(2u * seen_bytes, sizeof(*seen));
    if (seen == NULL)
        return false;
    uint8_t (*const seen_records)[STRONGHOLD_MAP_GM1_MAX_RECORDS] =
        (uint8_t (*)[STRONGHOLD_MAP_GM1_MAX_RECORDS])seen;
    uint8_t (*const seen_collections)[STRONGHOLD_MAP_GM1_MAX_RECORDS] =
        (uint8_t (*)[STRONGHOLD_MAP_GM1_MAX_RECORDS])(seen + seen_bytes);

    bool valid = true;
    for (size_t i = 0u; i < command_count; ++i) {
        StrongholdMapGm1ResolvedRecord resolved = { 0 };
        const StrongholdMapGm1DrawCommand *const command = &commands[i];
        if (!stronghold_map_gm1_catalog_resolve(
                catalog, command->global_record, &resolved) ||
            resolved.resource != command->resource ||
            resolved.local_record != command->local_record) {
            valid = false;
            break;
        }

        const uint32_t resource = (uint32_t)resolved.resource;
        if (resource >= STRONGHOLD_MAP_GM1_RESOURCE_COUNT ||
            resolved.local_record >= STRONGHOLD_MAP_GM1_MAX_RECORDS ||
            resolved.collection_first_entry >= STRONGHOLD_MAP_GM1_MAX_RECORDS) {
            valid = false;
            break;
        }

        ++stats->resolved_references;
        ++stats->resource_reference_counts[resource];
        if (resolved.entry.data_type == 3u)
            ++stats->type3_references;
        else if (resolved.entry.data_type == 5u)
            ++stats->type5_references;
        else {
            valid = false;
            break;
        }
        if (resolved.collection_part != 0u)
            ++stats->multipart_part_references;

        if (seen_records[resource][resolved.local_record] == 0u) {
            seen_records[resource][resolved.local_record] = 1u;
            ++stats->unique_local_records[resource];
        }
        if (seen_collections[resource][resolved.collection_first_entry] == 0u) {
            seen_collections[resource][resolved.collection_first_entry] = 1u;
            ++stats->referenced_collections[resource];
        }
    }

    free(seen);
    if (!valid)
        memset(stats, 0, sizeof(*stats));
    return valid;
}

void stronghold_map_gm1_catalog_free(StrongholdMapGm1Catalog *catalog)
{
    if (catalog == NULL)
        return;
    for (uint32_t i = 0u; i < STRONGHOLD_MAP_GM1_RESOURCE_COUNT; ++i)
        free_resource(&catalog->resources[i]);
    memset(catalog, 0, sizeof(*catalog));
}
