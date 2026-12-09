#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dirent.h>
#include <strings.h>

#include "map_directory.h"

enum {
    MAP_TILE_VALUES = 80400u,
    VALUE_HASH_SIZE = 131072u
};

static uint32_t read_value_le(const uint8_t *p, unsigned width)
{
    uint32_t value = 0u;
    for (unsigned i = 0u; i < width; ++i)
        value |= (uint32_t)p[i] << (8u * i);
    return value;
}

static bool inspect_section(uint32_t id)
{
    return (id >= 1001u && id <= 1008u) ||
           id == 1014u || id == 1027u ||
           id == 1033u || id == 1036u || id == 1037u ||
           id == 1045u || (id >= 1084u && id <= 1095u);
}

static void audit_map(const char *path)
{
    FILE *input = fopen(path, "rb");
    if (input == NULL) {
        printf("FAIL\t%s\topen\n", path);
        return;
    }
    if (fseek(input, 0, SEEK_END) != 0) {
        fclose(input);
        printf("FAIL\t%s\tseek\n", path);
        return;
    }
    const long length = ftell(input);
    if (length <= 0 || fseek(input, 0, SEEK_SET) != 0) {
        fclose(input);
        printf("FAIL\t%s\tempty_or_seek\n", path);
        return;
    }

    const size_t file_size = (size_t)length;
    uint8_t *file_data = (uint8_t *)malloc(file_size);
    if (file_data == NULL ||
        fread(file_data, 1u, file_size, input) != file_size) {
        free(file_data);
        fclose(input);
        printf("FAIL\t%s\tread\n", path);
        return;
    }
    fclose(input);

    StrongholdMapContainer container;
    if (!stronghold_map_container_parse(
            file_data, file_size, &container)) {
        free(file_data);
        printf("FAIL\t%s\tparse\n", path);
        return;
    }

    printf("MAP\t%s\tbytes=%zu\tsections=%u\tids=",
           path, file_size, (unsigned)container.directory.section_count);
    for (uint32_t i = 0u; i < container.directory.section_count; ++i) {
        const StrongholdMapSectionInfo *section =
            &container.directory.sections[i];
        printf("%s%u:%u/%u/%u",
               i == 0u ? "" : ",",
               (unsigned)section->id,
               (unsigned)section->uncompressed_size,
               (unsigned)section->stored_size,
               (unsigned)section->compression);
    }
    putchar('\n');

    for (uint32_t i = 0u; i < container.directory.section_count; ++i) {
        const StrongholdMapSectionInfo *section =
            &container.directory.sections[i];
        if (!inspect_section(section->id))
            continue;

        const size_t output_capacity = section->uncompressed_size;
        uint8_t *decoded = (uint8_t *)malloc(
            output_capacity == 0u ? 1u : output_capacity);
        size_t decoded_size = 0u;
        bool crc_valid = false;
        if (decoded == NULL ||
            !stronghold_map_directory_decode_section(
                file_data, file_size, container.directory_offset,
                &container.directory, section->id, decoded,
                output_capacity, &decoded_size, &crc_valid)) {
            printf("SECFAIL\t%s\t%u\t%u\n",
                   path, (unsigned)section->id,
                   (unsigned)section->uncompressed_size);
            free(decoded);
            continue;
        }

        unsigned width = 0u;
        if (decoded_size % MAP_TILE_VALUES == 0u) {
            const size_t candidate = decoded_size / MAP_TILE_VALUES;
            if (candidate == 1u || candidate == 2u || candidate == 4u)
                width = (unsigned)candidate;
        }

        uint32_t minimum = UINT32_MAX;
        uint32_t maximum = 0u;
        uint32_t zero_count = 0u;
        uint32_t unique_count = 0u;
        uint32_t *histogram = NULL;
        uint32_t *hash_keys = NULL;
        uint32_t *hash_counts = NULL;

        if (width == 1u || width == 2u) {
            const size_t count = width == 1u ? 256u : 65536u;
            histogram = (uint32_t *)calloc(count, sizeof(uint32_t));
            if (histogram == NULL) {
                free(decoded);
                free(file_data);
                return;
            }
        } else if (width == 4u) {
            hash_keys = (uint32_t *)calloc(
                VALUE_HASH_SIZE, sizeof(uint32_t));
            hash_counts = (uint32_t *)calloc(
                VALUE_HASH_SIZE, sizeof(uint32_t));
            if (hash_keys == NULL || hash_counts == NULL) {
                free(hash_keys);
                free(hash_counts);
                free(decoded);
                free(file_data);
                return;
            }
        }

        for (size_t offset = 0u;
             width != 0u && offset < decoded_size;
             offset += width) {
            const uint32_t value =
                read_value_le(decoded + offset, width);
            if (value < minimum)
                minimum = value;
            if (value > maximum)
                maximum = value;
            if (value == 0u)
                ++zero_count;

            if (histogram != NULL) {
                if (histogram[value]++ == 0u)
                    ++unique_count;
            } else if (hash_keys != NULL) {
                uint32_t slot =
                    (value * 2654435761u) & (VALUE_HASH_SIZE - 1u);
                while (hash_counts[slot] != 0u &&
                       hash_keys[slot] != value) {
                    slot = (slot + 1u) & (VALUE_HASH_SIZE - 1u);
                }
                if (hash_counts[slot] == 0u) {
                    hash_keys[slot] = value;
                    ++unique_count;
                }
                ++hash_counts[slot];
            }
        }

        printf("SEC\t%s\t%u\tuncomp=%zu\tstored=%u"
               "\tcompression=%u\twidth=%u\tvalues=%u"
               "\tmin=%u\tmax=%u\tzeros=%u\tunique=%u\tcrc=%u",
               path, (unsigned)section->id, decoded_size,
               (unsigned)section->stored_size,
               (unsigned)section->compression, width,
               width == 0u ? 0u : MAP_TILE_VALUES,
               width == 0u ? 0u : (unsigned)minimum,
               (unsigned)maximum, (unsigned)zero_count,
               (unsigned)unique_count, crc_valid ? 1u : 0u);

        uint32_t top_values[12] = {0};
        uint32_t top_counts[12] = {0};
        if (histogram != NULL) {
            const uint32_t limit = width == 1u ? 256u : 65536u;
            for (uint32_t value = 0u; value < limit; ++value) {
                if (histogram[value] == 0u)
                    continue;
                for (unsigned rank = 0u; rank < 12u; ++rank) {
                    if (histogram[value] > top_counts[rank]) {
                        for (unsigned move = 11u; move > rank; --move) {
                            top_counts[move] = top_counts[move - 1u];
                            top_values[move] = top_values[move - 1u];
                        }
                        top_counts[rank] = histogram[value];
                        top_values[rank] = value;
                        break;
                    }
                }
            }
        } else if (hash_keys != NULL) {
            for (uint32_t slot = 0u; slot < VALUE_HASH_SIZE; ++slot) {
                if (hash_counts[slot] == 0u)
                    continue;
                for (unsigned rank = 0u; rank < 12u; ++rank) {
                    if (hash_counts[slot] > top_counts[rank]) {
                        for (unsigned move = 11u; move > rank; --move) {
                            top_counts[move] = top_counts[move - 1u];
                            top_values[move] = top_values[move - 1u];
                        }
                        top_counts[rank] = hash_counts[slot];
                        top_values[rank] = hash_keys[slot];
                        break;
                    }
                }
            }
        }

        printf("\ttop=");
        for (unsigned rank = 0u; rank < 12u && top_counts[rank] != 0u; ++rank)
            printf("%s%u:%u", rank == 0u ? "" : ",",
                   top_values[rank], top_counts[rank]);

        if (histogram != NULL) {
            const uint32_t limit = width == 1u ? 256u : 65536u;
            printf("\thist=");
            bool first = true;
            for (uint32_t value = 0u; value < limit; ++value) {
                if (histogram[value] == 0u)
                    continue;
                printf("%s%u:%u", first ? "" : ",",
                       value, histogram[value]);
                first = false;
            }
        } else if (hash_keys != NULL) {
            printf("\thist=");
            bool first = true;
            for (uint32_t slot = 0u; slot < VALUE_HASH_SIZE; ++slot) {
                if (hash_counts[slot] == 0u)
                    continue;
                printf("%s%u:%u", first ? "" : ",",
                       hash_keys[slot], hash_counts[slot]);
                first = false;
            }
        }
        putchar('\n');

        free(histogram);
        free(hash_keys);
        free(hash_counts);
        free(decoded);
    }

    free(file_data);
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    DIR *directory = opendir(argv[1]);
    if (directory == NULL)
        return 3;

    struct dirent *entry;
    char path[4096];
    while ((entry = readdir(directory)) != NULL) {
        const size_t length = strlen(entry->d_name);
        if (length < 4u ||
            strcasecmp(entry->d_name + length - 4u, ".map") != 0)
            continue;
        if (snprintf(path, sizeof(path), "%s/%s",
                     argv[1], entry->d_name) >= (int)sizeof(path))
            continue;
        audit_map(path);
    }
    closedir(directory);
    return 0;
}
