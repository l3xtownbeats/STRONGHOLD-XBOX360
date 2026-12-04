#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>

#include "map_directory.h"
#include "gm1_registry.h"
#include "stronghold1_registry_fixture.h"

static uint32_t read_u16_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
}

static const StrongholdMapSectionInfo *find_section(
    const StrongholdMapDirectory *directory, uint32_t id)
{
    for (uint32_t i = 0u; i < directory->section_count; ++i) {
        if (directory->sections[i].id == id)
            return &directory->sections[i];
    }
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;

    StrongholdGm1PictureFile files[REGISTRY_COUNT];
    for (size_t i = 0u; i < REGISTRY_COUNT; ++i) {
        files[i].name = registry_names[i];
        files[i].entry_count = registry_counts[i];
        files[i].first_picture = 0u;
    }

    StrongholdGm1PictureRegistry registry;
    if (!stronghold_gm1_picture_registry_build(
            files, REGISTRY_COUNT, &registry))
        return 3;

    FILE *input = fopen(argv[1], "rb");
    if (input == NULL)
        return 4;
    if (fseek(input, 0, SEEK_END) != 0) {
        fclose(input);
        return 5;
    }
    const long file_length = ftell(input);
    if (file_length <= 0 || fseek(input, 0, SEEK_SET) != 0) {
        fclose(input);
        return 6;
    }

    const size_t file_size = (size_t)file_length;
    uint8_t *file_data = (uint8_t *)malloc(file_size);
    if (file_data == NULL ||
        fread(file_data, 1u, file_size, input) != file_size) {
        free(file_data);
        fclose(input);
        return 7;
    }
    fclose(input);

    StrongholdMapContainer container;
    if (!stronghold_map_container_parse(
            file_data, file_size, &container)) {
        free(file_data);
        return 8;
    }

    const StrongholdMapSectionInfo *gfx =
        find_section(&container.directory, 1001u);
    const StrongholdMapSectionInfo *aux =
        find_section(&container.directory, 1033u);
    if (gfx == NULL || gfx->uncompressed_size != 160800u) {
        free(file_data);
        return 9;
    }

    uint8_t *decoded = (uint8_t *)malloc(gfx->uncompressed_size);
    if (decoded == NULL) {
        free(file_data);
        return 10;
    }

    size_t decoded_size = 0u;
    bool crc_valid = false;
    if (!stronghold_map_directory_decode_section(
            file_data, file_size, container.directory_offset,
            &container.directory, 1001u, decoded,
            gfx->uncompressed_size, &decoded_size, &crc_valid) ||
        decoded_size != 160800u || !crc_valid) {
        free(decoded);
        free(file_data);
        return 11;
    }

    uint8_t *aux_decoded = NULL;
    if (aux != NULL) {
        if (aux->uncompressed_size != 160800u) {
            free(decoded);
            free(file_data);
            return 12;
        }
        aux_decoded = (uint8_t *)malloc(aux->uncompressed_size);
        size_t aux_size = 0u;
        bool aux_crc = false;
        if (aux_decoded == NULL ||
            !stronghold_map_directory_decode_section(
                file_data, file_size, container.directory_offset,
                &container.directory, 1033u, aux_decoded,
                aux->uncompressed_size, &aux_size, &aux_crc) ||
            aux_size != 160800u || !aux_crc) {
            free(aux_decoded);
            free(decoded);
            free(file_data);
            return 13;
        }
    }

    uint32_t nonzero_values = 0u;
    uint32_t zero_values = 0u;
    uint32_t max_valid_id = 0u;
    uint32_t unique_ids = 0u;
    uint32_t ffff_sentinel_candidates = 0u;
    uint32_t ffff_section1033_matches = 0u;
    uint32_t unresolved_ids = 0u;
    uint8_t seen[65536] = {0};
    uint32_t *slot_hits =
        (uint32_t *)calloc(REGISTRY_COUNT, sizeof(uint32_t));
    if (slot_hits == NULL) {
        free(aux_decoded);
        free(decoded);
        free(file_data);
        return 14;
    }

    for (size_t offset = 0u; offset < decoded_size; offset += 2u) {
        const uint32_t picture_id = read_u16_le(decoded + offset);
        if (picture_id == 0u) {
            ++zero_values;
            continue;
        }
        ++nonzero_values;

        /* Keep 0xFFFF explicit: do not clamp or resolve it as a picture ID. */
        if (picture_id == 0xFFFFu) {
            ++ffff_sentinel_candidates;
            if (aux_decoded != NULL &&
                read_u16_le(aux_decoded + offset) == 0xFFFFu)
                ++ffff_section1033_matches;
            continue;
        }

        if (picture_id > max_valid_id)
            max_valid_id = picture_id;
        if (seen[picture_id] == 0u) {
            seen[picture_id] = 1u;
            ++unique_ids;
        }

        size_t file_index = 0u;
        uint32_t entry_index = 0u;
        if (!stronghold_gm1_picture_registry_resolve(
                &registry, picture_id, &file_index, &entry_index)) {
            ++unresolved_ids;
            continue;
        }
        if (entry_index >= files[file_index].entry_count) {
            ++unresolved_ids;
            continue;
        }
        ++slot_hits[file_index];
    }

    uint32_t resolved_slots = 0u;
    for (size_t i = 0u; i < REGISTRY_COUNT; ++i) {
        if (slot_hits[i] != 0u)
            ++resolved_slots;
    }

    printf("%s\tbytes=%zu\tvalues=%u\tzeros=%u\tmax_valid=%u"
           "\tunique_ids=%u\tffff_sentinel=%u\tresolved_slots=%u"
           "\tinvalid=%u\tffff_section1033_matches=%u\tcrc=%u\n",
           argv[1], file_size, nonzero_values, zero_values,
           max_valid_id, unique_ids, ffff_sentinel_candidates,
           resolved_slots, unresolved_ids, ffff_section1033_matches,
           crc_valid ? 1u : 0u);

    free(slot_hits);
    free(aux_decoded);
    free(decoded);
    free(file_data);
    return unresolved_ids == 0u ? 0 : 15;
}
