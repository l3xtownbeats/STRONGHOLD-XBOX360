#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#include "map_directory.h"
#include "gm1_registry.h"
#include "stronghold1_registry_fixture.h"

static uint32_t read_u16_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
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
    const long length = ftell(input);
    if (length <= 0 || fseek(input, 0, SEEK_SET) != 0) {
        fclose(input);
        return 6;
    }
    const size_t file_size = (size_t)length;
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

    const StrongholdMapSectionInfo *gfx = NULL;
    for (uint32_t i = 0u; i < container.directory.section_count; ++i) {
        if (container.directory.sections[i].id == 1001u) {
            gfx = &container.directory.sections[i];
            break;
        }
    }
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

    uint32_t hits[REGISTRY_COUNT] = {0};
    for (size_t offset = 0u; offset < decoded_size; offset += 2u) {
        const uint32_t picture_id = read_u16_le(decoded + offset);
        if (picture_id == 0u || picture_id == 0xFFFFu)
            continue;

        size_t file_index = 0u;
        uint32_t entry_index = 0u;
        if (!stronghold_gm1_picture_registry_resolve(
                &registry, picture_id, &file_index, &entry_index) ||
            entry_index >= files[file_index].entry_count) {
            free(decoded);
            free(file_data);
            return 12;
        }
        ++hits[file_index];
    }

    printf("MAP\t%s", argv[1]);
    for (size_t i = 0u; i < REGISTRY_COUNT; ++i) {
        if (hits[i] != 0u)
            printf("\t%zu=%u", i, hits[i]);
    }
    putchar('\n');

    free(decoded);
    free(file_data);
    return 0;
}
