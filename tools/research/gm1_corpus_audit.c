#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#include "gm1_decode.h"

static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;

    FILE *input = fopen(argv[1], "rb");
    if (input == NULL)
        return 3;
    if (fseek(input, 0, SEEK_END) != 0) {
        fclose(input);
        return 4;
    }
    const long length = ftell(input);
    if (length < 88L + 5120L || fseek(input, 0, SEEK_SET) != 0) {
        fclose(input);
        return 5;
    }

    const size_t file_size = (size_t)length;
    uint8_t *file_data = (uint8_t *)malloc(file_size);
    if (file_data == NULL ||
        fread(file_data, 1u, file_size, input) != file_size) {
        free(file_data);
        fclose(input);
        return 6;
    }
    fclose(input);

    const uint32_t entry_count = read_u32_le(file_data + 12u);
    const uint32_t data_type = read_u32_le(file_data + 20u);
    if (entry_count == 0u || entry_count > 2048u ||
        data_type < 1u || data_type > 7u) {
        free(file_data);
        return 7;
    }

    for (uint32_t i = 0u; i < entry_count; ++i) {
        StrongholdGm1EntryInfo info;
        if (!stronghold_gm1_get_entry_info(
                file_data, file_size, i, &info)) {
            fprintf(stderr, "ENTRY_INFO_FAIL file=%s index=%u\n", argv[1], i);
            free(file_data);
            return 8;
        }
    }

    uint32_t decoded_entries = 0u;
    uint32_t tile_collections = 0u;
    if (data_type == 3u) {
        StrongholdGm1Tileset tileset;
        if (!stronghold_gm1_decode_tiles(
                file_data, file_size, &tileset)) {
            fprintf(stderr, "TILE_DIAMOND_DECODE_FAIL file=%s\n", argv[1]);
            free(file_data);
            return 9;
        }
        if (tileset.tile_count != entry_count) {
            stronghold_gm1_tileset_free(&tileset);
            free(file_data);
            return 10;
        }
        stronghold_gm1_tileset_free(&tileset);

        StrongholdGm1TileCollections collections;
        if (!stronghold_gm1_decode_tile_collections(
                file_data, file_size, &collections)) {
            fprintf(stderr, "TILE_COLLECTION_DECODE_FAIL file=%s\n", argv[1]);
            free(file_data);
            return 11;
        }
        tile_collections = collections.collection_count;
        stronghold_gm1_tile_collections_free(&collections);
        decoded_entries = entry_count;
    } else {
        for (uint32_t i = 0u; i < entry_count; ++i) {
            StrongholdGm1Image image;
            if (!stronghold_gm1_decode_image(
                    file_data, file_size, i, &image)) {
                fprintf(stderr,
                        "IMAGE_DECODE_FAIL file=%s index=%u type=%u\n",
                        argv[1], i, data_type);
                free(file_data);
                return 12;
            }
            stronghold_gm1_image_free(&image);
            ++decoded_entries;
        }
    }

    printf("GM1\t%s\tbytes=%zu\tentries=%u\ttype=%u"
           "\tdecoded_entries=%u\ttile_collections=%u\n",
           argv[1], file_size, entry_count, data_type,
           decoded_entries, tile_collections);
    free(file_data);
    return 0;
}
