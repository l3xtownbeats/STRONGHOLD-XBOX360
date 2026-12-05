#include "gm1_decode.h"
#include "map_directory.h"
#include "map_gm1_binding.h"
#include "map_gm1_catalog.h"
#include "map_gm1_crosswalk.h"
#include "map_gm1_draw_list.h"
#include "map_gm1_placement.h"
#include "map_gm1_scene.h"
#include "map_tiles.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAP_MAX_BYTES = 8 * 1024 * 1024,
    GM1_MAX_BYTES = 16 * 1024 * 1024
};

static uint8_t *read_file(const char *path, size_t max_bytes, size_t *size_out)
{
    if (path == NULL || size_out == NULL)
        return NULL;
    *size_out = 0u;

    FILE *stream = fopen(path, "rb");
    if (stream == NULL)
        return NULL;
    if (fseek(stream, 0, SEEK_END) != 0) {
        fclose(stream);
        return NULL;
    }
    const long end = ftell(stream);
    if (end <= 0L || (uint64_t)end > (uint64_t)max_bytes ||
        fseek(stream, 0, SEEK_SET) != 0) {
        fclose(stream);
        return NULL;
    }

    const size_t size = (size_t)end;
    uint8_t *data = (uint8_t *)malloc(size);
    if (data == NULL) {
        fclose(stream);
        return NULL;
    }
    const size_t got = fread(data, 1u, size, stream);
    const bool read_ok = got == size && ferror(stream) == 0;
    fclose(stream);
    if (!read_ok) {
        free(data);
        return NULL;
    }
    *size_out = size;
    return data;
}

static bool path_join(char *out, size_t capacity,
                      const char *directory, const char *filename)
{
    if (out == NULL || capacity == 0u || directory == NULL || filename == NULL)
        return false;
    const size_t directory_len = strlen(directory);
    const char *separator =
        directory_len != 0u &&
        (directory[directory_len - 1u] == '/' ||
         directory[directory_len - 1u] == '\\') ? "" : "/";
    const int written = snprintf(out, capacity, "%s%s%s",
                                 directory, separator, filename);
    return written > 0 && (size_t)written < capacity;
}

static bool verify_resource_payload(
    const uint8_t *file_data,
    size_t file_size,
    const StrongholdMapGm1ResourceInfo *descriptor,
    const StrongholdMapGm1CatalogResource *catalog_resource)
{
    if (file_data == NULL || descriptor == NULL || catalog_resource == NULL)
        return false;

    StrongholdGm1EntryInfo first = { 0 };
    if (!stronghold_gm1_get_entry_info(file_data, file_size, 0u, &first) ||
        first.entry_count != descriptor->record_count ||
        first.data_type != descriptor->gm1_type)
        return false;

    if (descriptor->gm1_type == 3u) {
        StrongholdGm1Tileset tileset = { 0 };
        StrongholdGm1TileCollections collections = { 0 };
        const bool tiles_ok = stronghold_gm1_decode_tiles(
            file_data, file_size, &tileset);
        const bool collections_ok = stronghold_gm1_decode_tile_collections(
            file_data, file_size, &collections);
        const bool valid = tiles_ok && collections_ok &&
            tileset.tile_count == descriptor->record_count &&
            collections.collection_count == catalog_resource->collection_count;
        stronghold_gm1_tile_collections_free(&collections);
        stronghold_gm1_tileset_free(&tileset);
        return valid;
    }

    if (descriptor->gm1_type == 5u) {
        uint32_t decoded = 0u;
        for (uint32_t entry = 0u; entry < first.entry_count; ++entry) {
            StrongholdGm1Image image = { 0 };
            if (!stronghold_gm1_decode_image(
                    file_data, file_size, entry, &image)) {
                return false;
            }
            if (image.width == 0u || image.height <= 7u ||
                image.rgba == NULL || image.rgba_bytes == 0u) {
                stronghold_gm1_image_free(&image);
                return false;
            }
            ++decoded;
            stronghold_gm1_image_free(&image);
        }
        return decoded == descriptor->record_count;
    }
    return false;
}

static int fail(const char *stage, const char *detail)
{
    fprintf(stderr, "FAIL:%s:%s\n", stage, detail != NULL ? detail : "");
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 3 || argv[1] == NULL || argv[2] == NULL) {
        fprintf(stderr,
                "usage: audit_map_gm1_bindings <map-file> <gm-directory>\n");
        return 2;
    }

    int exit_code = 1;
    size_t map_size = 0u;
    uint8_t *map_data = read_file(argv[1], MAP_MAX_BYTES, &map_size);
    uint8_t *section_data = NULL;
    StrongholdMapGm1Catalog catalog = { 0 };
    StrongholdMapGm1DrawCommand *commands = NULL;
    StrongholdMapGm1Binding *bindings = NULL;
    StrongholdMapGm1PlacedPart *placed_records = NULL;
    StrongholdMapGm1ScenePart *scene_records = NULL;

    if (map_data == NULL)
        return fail("map-read", argv[1]);

    StrongholdMapContainer container = { 0 };
    if (!stronghold_map_container_parse(map_data, map_size, &container)) {
        exit_code = fail("map-container", "MAP structure rejected");
        goto cleanup;
    }

    const StrongholdMapSectionInfo *section1002 = NULL;
    for (uint32_t i = 0u; i < container.directory.section_count; ++i) {
        if (container.directory.sections[i].id == 1002u) {
            section1002 = &container.directory.sections[i];
            break;
        }
    }
    if (section1002 == NULL ||
        section1002->uncompressed_size !=
            STRONGHOLD_MAP_SERIALIZED_TILE_COUNT * 2u) {
        exit_code = fail("map-section-1002", "missing or unexpected payload size");
        goto cleanup;
    }

    section_data = (uint8_t *)malloc(section1002->uncompressed_size);
    if (section_data == NULL) {
        exit_code = fail("allocation", "section 1002");
        goto cleanup;
    }
    size_t decoded_size = 0u;
    bool section_crc_ok = false;
    if (!stronghold_map_directory_decode_section(
            map_data, map_size, container.directory_offset,
            &container.directory, 1002u,
            section_data, section1002->uncompressed_size,
            &decoded_size, &section_crc_ok) ||
        decoded_size != section1002->uncompressed_size || !section_crc_ok) {
        exit_code = fail("map-section-1002", "DCL decode/CRC mismatch");
        goto cleanup;
    }

    StrongholdMapTileLayer layer = { 0 };
    if (!stronghold_map_tile_layer_init(
            section_data, decoded_size, 2u, &layer)) {
        exit_code = fail("map-section-1002", "not an 80,400 x uint16 stream");
        goto cleanup;
    }

    for (uint32_t resource = 0u;
         resource < (uint32_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT;
         ++resource) {
        StrongholdMapGm1ResourceInfo descriptor = { 0 };
        if (!stronghold_map_gm1_get_resource_info(
                (StrongholdMapGm1Resource)resource, &descriptor)) {
            exit_code = fail("gm1-descriptor", "resource table rejected");
            goto cleanup;
        }

        char path[1024];
        if (!path_join(path, sizeof(path), argv[2], descriptor.filename)) {
            exit_code = fail("gm1-path", descriptor.filename);
            goto cleanup;
        }

        size_t file_size = 0u;
        uint8_t *file_data = read_file(path, GM1_MAX_BYTES, &file_size);
        if (file_data == NULL) {
            exit_code = fail("gm1-read", path);
            goto cleanup;
        }

        const bool catalog_ok = stronghold_map_gm1_catalog_add_resource(
            &catalog, (StrongholdMapGm1Resource)resource,
            file_data, file_size);
        const bool payload_ok = catalog_ok && verify_resource_payload(
            file_data, file_size, &descriptor, &catalog.resources[resource]);
        free(file_data);
        if (!catalog_ok || !payload_ok) {
            exit_code = fail("gm1-payload", descriptor.filename);
            goto cleanup;
        }
    }

    if (!stronghold_map_gm1_catalog_is_complete(&catalog)) {
        exit_code = fail("gm1-catalog", "not all six registered resources loaded");
        goto cleanup;
    }

    commands = (StrongholdMapGm1DrawCommand *)calloc(
        layer.element_count, sizeof(*commands));
    if (commands == NULL) {
        exit_code = fail("allocation", "MAP draw commands");
        goto cleanup;
    }

    StrongholdMapGm1DrawListStats draw_stats = { 0 };
    if (!stronghold_map_build_gm1_draw_list(
            &layer, commands, layer.element_count, &draw_stats)) {
        exit_code = fail("map-draw-list", "typed crosswalk rejected");
        goto cleanup;
    }
    if (draw_stats.command_count + draw_stats.unresolved_count !=
        layer.element_count || draw_stats.unresolved_count != 0u) {
        exit_code = fail("map-crosswalk", "unmapped section-1002 values");
        goto cleanup;
    }

    StrongholdMapGm1CatalogStats metadata_stats = { 0 };
    if (!stronghold_map_gm1_catalog_analyze_draw_list(
            &catalog, commands, draw_stats.command_count, &metadata_stats)) {
        exit_code = fail("gm1-metadata", "record identity mismatch");
        goto cleanup;
    }

    StrongholdMapGm1ResourceBank banks[STRONGHOLD_MAP_GM1_RESOURCE_COUNT] = { 0 };
    if (!stronghold_map_gm1_catalog_get_resource_banks(&catalog, banks)) {
        exit_code = fail("gm1-banks", "resource bank view rejected");
        goto cleanup;
    }

    if (draw_stats.command_count >
        SIZE_MAX / sizeof(*bindings)) {
        exit_code = fail("allocation", "binding size overflow");
        goto cleanup;
    }
    bindings = (StrongholdMapGm1Binding *)calloc(
        draw_stats.command_count, sizeof(*bindings));
    if (draw_stats.command_count != 0u && bindings == NULL) {
        exit_code = fail("allocation", "GM1 bindings");
        goto cleanup;
    }

    if (draw_stats.command_count >
            SIZE_MAX / sizeof(*placed_records) ||
        draw_stats.command_count > SIZE_MAX / sizeof(*scene_records)) {
        exit_code = fail("allocation", "scene size overflow");
        goto cleanup;
    }
    placed_records = (StrongholdMapGm1PlacedPart *)calloc(
        draw_stats.command_count, sizeof(*placed_records));
    scene_records = (StrongholdMapGm1ScenePart *)calloc(
        draw_stats.command_count, sizeof(*scene_records));
    if (draw_stats.command_count != 0u &&
        (placed_records == NULL || scene_records == NULL)) {
        exit_code = fail("allocation", "scene records");
        goto cleanup;
    }

    if (!stronghold_map_bind_gm1_draw_commands(
            commands, draw_stats.command_count, banks,
            bindings, draw_stats.command_count)) {
        exit_code = fail("gm1-binding", "one or more references did not bind");
        goto cleanup;
    }

    uint32_t collection_bindings = 0u;
    uint32_t image_bindings = 0u;
    uint32_t placed_parts = 0u;
    for (size_t i = 0u; i < draw_stats.command_count; ++i) {
        const StrongholdMapGm1DrawCommand *const command = &commands[i];
        const uint32_t resource_id = (uint32_t)command->resource;
        if (resource_id >= STRONGHOLD_MAP_GM1_RESOURCE_COUNT) {
            exit_code = fail("gm1-placement", "invalid resource id");
            goto cleanup;
        }
        const StrongholdMapGm1CatalogResource *const resource =
            &catalog.resources[resource_id];
        if (command->local_record >= resource->record_count ||
            resource->entries == NULL) {
            exit_code = fail("gm1-placement", "local record out of bounds");
            goto cleanup;
        }

        const StrongholdGm1TileCollection *collection = NULL;
        if (bindings[i].kind ==
            STRONGHOLD_GM1_BINDING_TILE_COLLECTION_PART) {
            if (bindings[i].collection_index >= resource->collection_count ||
                resource->collections == NULL) {
                exit_code = fail("gm1-placement", "collection index out of bounds");
                goto cleanup;
            }
            collection = &resource->collections[bindings[i].collection_index];
            ++collection_bindings;
        } else if (bindings[i].kind == STRONGHOLD_GM1_BINDING_IMAGE) {
            ++image_bindings;
        } else {
            exit_code = fail("gm1-placement", "unknown binding kind");
            goto cleanup;
        }

        if (!stronghold_map_gm1_place_bound_part(
                command, &bindings[i], collection,
                &resource->entries[command->local_record], &placed_records[i])) {
            exit_code = fail("gm1-placement", "local rectangle or part contract failed");
            goto cleanup;
        }
        if (placed_records[i].tile_x != command->tile_x ||
            placed_records[i].tile_y != command->tile_y ||
            placed_records[i].serialized_index != command->serialized_index) {
            exit_code = fail("gm1-placement", "MAP tile anchor changed");
            goto cleanup;
        }
        ++placed_parts;
    }

    if (placed_parts != draw_stats.command_count) {
        exit_code = fail("gm1-placement", "not all commands placed");
        goto cleanup;
    }

    if (!stronghold_map_build_gm1_scene(
            placed_records, placed_parts, scene_records,
            draw_stats.command_count)) {
        exit_code = fail("gm1-scene", "MAP lattice/painter-order validation failed");
        goto cleanup;
    }

    uint32_t unique_global_ids = 0u;
    for (uint32_t resource = 0u;
         resource < (uint32_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT;
         ++resource)
        unique_global_ids += metadata_stats.unique_local_records[resource];

    printf(
        "MAP_GM1_BINDING_AUDIT_V1,status=PASS,map_bytes=%zu,"
        "map_section_1002_bytes=%zu,cells=%u,unique_ids=%u,"
        "mapped=%u,unmapped=%u,type3=%u,type5=%u,multipart_part_refs=%u,"
        "collection_bindings=%u,image_bindings=%u,placements=%u,scene_parts=%u\n",
        map_size, decoded_size,
        (unsigned)layer.element_count,
        (unsigned)unique_global_ids,
        (unsigned)draw_stats.command_count,
        (unsigned)draw_stats.unresolved_count,
        (unsigned)metadata_stats.type3_references,
        (unsigned)metadata_stats.type5_references,
        (unsigned)metadata_stats.multipart_part_references,
        (unsigned)collection_bindings,
        (unsigned)image_bindings,
        (unsigned)placed_parts,
        (unsigned)placed_parts);
    for (uint32_t resource = 0u;
         resource < (uint32_t)STRONGHOLD_MAP_GM1_RESOURCE_COUNT;
         ++resource) {
        StrongholdMapGm1ResourceInfo descriptor = { 0 };
        if (!stronghold_map_gm1_get_resource_info(
                (StrongholdMapGm1Resource)resource, &descriptor))
            continue;
        printf("RESOURCE,%s,type=%u,refs=%u,unique_records=%u,collections=%u\n",
               descriptor.filename,
               (unsigned)descriptor.gm1_type,
               (unsigned)metadata_stats.resource_reference_counts[resource],
               (unsigned)metadata_stats.unique_local_records[resource],
               (unsigned)metadata_stats.referenced_collections[resource]);
    }
    exit_code = 0;

cleanup:
    free(scene_records);
    free(placed_records);
    free(bindings);
    free(commands);
    stronghold_map_gm1_catalog_free(&catalog);
    free(section_data);
    free(map_data);
    return exit_code;
}
