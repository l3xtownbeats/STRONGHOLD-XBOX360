#include "map_directory.h"
#include "map_tiles.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAP_PROBE_MAX_FILE_BYTES = 8 * 1024 * 1024 };
static const uint32_t section_ids[] = {1001u, 1005u, 1006u, 1036u, 1037u, 1045u, 1049u};

static void json_string(const char *value)
{
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)value; *p != 0u; ++p) {
        if (*p == '"' || *p == '\\') {
            putchar('\\');
            putchar((int)*p);
        } else if (*p < 0x20u) {
            printf("\\u%04x", (unsigned)*p);
        } else {
            putchar((int)*p);
        }
    }
    putchar('"');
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

static uint8_t section_element_width(uint32_t id)
{
    return (id == 1005u || id == 1006u || id == 1037u ||
            id == 1045u || id == 1049u) ? 1u : 2u;
}

static void print_section_stats(const uint8_t *data, size_t byte_count, uint8_t width)
{
    uint8_t seen[65536] = {0};
    uint32_t histogram[256] = {0};
    const size_t element_count = byte_count / width;
    uint32_t minimum = UINT32_MAX;
    uint32_t maximum = 0u;
    uint32_t zero_count = 0u;
    uint32_t greater_than_255 = 0u;
    uint32_t greater_equal_512 = 0u;
    uint32_t distinct_count = 0u;
    uint64_t sum = 0u;

    for (size_t i = 0u; i < element_count; ++i) {
        const size_t offset = i * width;
        const uint32_t value = width == 1u
            ? data[offset]
            : (uint32_t)data[offset] | ((uint32_t)data[offset + 1u] << 8);
        if (value < minimum)
            minimum = value;
        if (value > maximum)
            maximum = value;
        if (value == 0u)
            ++zero_count;
        if (value > 255u)
            ++greater_than_255;
        if (value >= 512u)
            ++greater_equal_512;
        if (seen[value] == 0u) {
            seen[value] = 1u;
            ++distinct_count;
        }
        if (width == 1u)
            ++histogram[value];
        sum += value;
    }

    printf("{\"element_width\":%u,\"element_count\":%zu,"
           "\"min\":%" PRIu32 ",\"max\":%" PRIu32
           ",\"zero_count\":%" PRIu32 ",\"distinct_count\":%" PRIu32
           ",\"sum\":%" PRIu64 ",\"gt255\":%" PRIu32
           ",\"ge512\":%" PRIu32,
           (unsigned)width, element_count, minimum, maximum, zero_count,
           distinct_count, sum, greater_than_255, greater_equal_512);

    if (width == 1u) {
        fputs(",\"histogram\":[", stdout);
        for (size_t i = 0u; i < 256u; ++i) {
            if (i != 0u)
                putchar(',');
            printf("%" PRIu32, histogram[i]);
        }
        putchar(']');
    }
    putchar('}');
}

static bool decode_section_copy(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint32_t id,
    uint8_t **decoded_out)
{
    const StrongholdMapSectionInfo *entry = find_section(directory, id);
    if (decoded_out == NULL)
        return false;
    *decoded_out = NULL;
    if (entry == NULL || entry->uncompressed_size != 80400u)
        return false;

    uint8_t *decoded = (uint8_t *)malloc((size_t)entry->uncompressed_size);
    if (decoded == NULL)
        return false;
    size_t decoded_size = 0u;
    bool crc_matches = false;
    const bool ok = stronghold_map_directory_decode_section(
        file_data, file_size, directory_offset, directory, id,
        decoded, (size_t)entry->uncompressed_size, &decoded_size, &crc_matches);
    if (!ok || decoded_size != 80400u || !crc_matches) {
        free(decoded);
        return false;
    }
    *decoded_out = decoded;
    return true;
}

static bool print_height_relation(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory)
{
    uint8_t *section_1005 = NULL;
    uint8_t *section_1045 = NULL;
    if (!decode_section_copy(file_data, file_size, directory_offset,
                             directory, 1005u, &section_1005) ||
        !decode_section_copy(file_data, file_size, directory_offset,
                             directory, 1045u, &section_1045)) {
        free(section_1005);
        free(section_1045);
        fputs("{\"present\":false}", stdout);
        return false;
    }

    uint32_t equal_count = 0u;
    uint32_t greater_count = 0u;
    uint32_t lower_count = 0u;
    uint32_t abs_delta_gt_one = 0u;
    int32_t minimum_delta = INT32_MAX;
    int32_t maximum_delta = INT32_MIN;
    int64_t sum_delta = 0;
    uint64_t abs_delta_sum = 0u;

    for (size_t i = 0u; i < 80400u; ++i) {
        const int32_t delta = (int32_t)section_1005[i] -
                              (int32_t)section_1045[i];
        if (delta == 0) {
            ++equal_count;
        } else if (delta > 0) {
            ++greater_count;
        } else {
            ++lower_count;
        }
        if (delta < minimum_delta)
            minimum_delta = delta;
        if (delta > maximum_delta)
            maximum_delta = delta;
        if (delta > 1 || delta < -1)
            ++abs_delta_gt_one;
        sum_delta += delta;
        abs_delta_sum += (uint64_t)(delta < 0 ? -delta : delta);
    }

    printf("{\"present\":true,\"compared_tiles\":80400,"
           "\"equal\":%" PRIu32 ",\"section_1005_gt_1045\":%" PRIu32
           ",\"section_1005_lt_1045\":%" PRIu32
           ",\"delta_min\":%" PRId32 ",\"delta_max\":%" PRId32
           ",\"delta_sum\":%" PRId64 ",\"abs_delta_sum\":%" PRIu64
           ",\"abs_delta_gt_one\":%" PRIu32 "}",
           equal_count, greater_count, lower_count, minimum_delta,
           maximum_delta, sum_delta, abs_delta_sum, abs_delta_gt_one);

    free(section_1005);
    free(section_1045);
    return true;
}

static uint32_t expected_centered_domain_cells(uint16_t map_size)
{
    switch (map_size) {
    case 160u: return 25600u;
    case 200u: return 40000u;
    case 300u: return 70200u;
    case 400u: return 80400u;
    default: return 0u;
    }
}

/* Profile raw payloads against section-1050 bounds. Outside values are
 * reported as evidence, not rejected or translated into gameplay semantics. */
static bool print_centered_bounds_profile(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint16_t map_size)
{
    static const uint32_t profile_ids[] = {1005u, 1006u, 1049u};
    const uint32_t origin =
        (STRONGHOLD_MAP_TILE_SIDE - (uint32_t)map_size) / 2u;
    const uint32_t limit = origin + map_size;
    const uint32_t expected = expected_centered_domain_cells(map_size);
    if (expected == 0u)
        return false;

    uint32_t domain_cells = 0u;
    for (uint32_t i = 0u; i < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++i) {
        StrongholdMapTilePosition position;
        if (!stronghold_map_tile_position(i, &position))
            return false;
        if (position.tile_x >= origin && position.tile_x < limit &&
            position.tile_y >= origin && position.tile_y < limit)
            ++domain_cells;
    }

    printf("{\"origin\":%" PRIu32 ",\"limit_exclusive\":%" PRIu32
           ",\"centered_square_area\":%" PRIu32
           ",\"serialized_diamond_cells_in_bounds\":%" PRIu32
           ",\"expected_diamond_cells\":%" PRIu32
           ",\"geometry_count_matches\":%s,\"sections\":{",
           origin, limit, (uint32_t)map_size * (uint32_t)map_size,
           domain_cells, expected, domain_cells == expected ? "true" : "false");

    bool all_valid = domain_cells == expected;
    for (size_t layer_index = 0u;
         layer_index < sizeof(profile_ids) / sizeof(profile_ids[0]);
         ++layer_index) {
        const uint32_t id = profile_ids[layer_index];
        const StrongholdMapSectionInfo *entry = find_section(directory, id);
        uint8_t *decoded = NULL;
        if (layer_index != 0u)
            putchar(',');
        printf("\"%" PRIu32 "\":", id);

        if (entry == NULL) {
            fputs("{\"present\":false}", stdout);
            continue;
        }
        if (!decode_section_copy(file_data, file_size, directory_offset,
                                 directory, id, &decoded)) {
            fputs("{\"present\":true,\"decode_ok\":false}", stdout);
            all_valid = false;
            continue;
        }

        uint32_t nonzero_inside = 0u;
        uint32_t nonzero_outside = 0u;
        uint32_t edge_x_min = 0u;
        uint32_t edge_x_max = 0u;
        uint32_t edge_y_min = 0u;
        uint32_t edge_y_max = 0u;
        uint32_t example_count = 0u;
        uint16_t examples_x[6] = {0u};
        uint16_t examples_y[6] = {0u};
        uint8_t examples_value[6] = {0u};

        for (uint32_t i = 0u; i < STRONGHOLD_MAP_SERIALIZED_TILE_COUNT; ++i) {
            StrongholdMapTilePosition position;
            if (!stronghold_map_tile_position(i, &position)) {
                free(decoded);
                return false;
            }
            const uint8_t value = decoded[i];
            const bool inside =
                position.tile_x >= origin && position.tile_x < limit &&
                position.tile_y >= origin && position.tile_y < limit;
            if (inside) {
                if (value != 0u) {
                    ++nonzero_inside;
                    if (position.tile_x == origin)
                        ++edge_x_min;
                    if ((uint32_t)position.tile_x + 1u == limit)
                        ++edge_x_max;
                    if (position.tile_y == origin)
                        ++edge_y_min;
                    if ((uint32_t)position.tile_y + 1u == limit)
                        ++edge_y_max;
                }
            } else if (value != 0u) {
                ++nonzero_outside;
                if (example_count < 6u) {
                    examples_x[example_count] = position.tile_x;
                    examples_y[example_count] = position.tile_y;
                    examples_value[example_count] = value;
                    ++example_count;
                }
            }
        }

        printf("{\"present\":true,\"decode_ok\":true,"
               "\"nonzero_inside\":%" PRIu32
               ",\"nonzero_outside\":%" PRIu32
               ",\"edge_nonzero\":{\"x_min\":%" PRIu32
               ",\"x_max\":%" PRIu32
               ",\"y_min\":%" PRIu32
               ",\"y_max\":%" PRIu32
               "},\"outside_examples\":[",
               nonzero_inside, nonzero_outside,
               edge_x_min, edge_x_max, edge_y_min, edge_y_max);
        for (uint32_t i = 0u; i < example_count; ++i) {
            if (i != 0u)
                putchar(',');
            printf("[%u,%u,%u]", (unsigned)examples_x[i],
                   (unsigned)examples_y[i], (unsigned)examples_value[i]);
        }
        fputs("]}", stdout);
        free(decoded);
    }
    fputs("}", stdout);
    return all_valid;
}

static bool probe_section(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint32_t id)
{
    const StrongholdMapSectionInfo *entry = find_section(directory, id);
    printf("\"%" PRIu32 "\":", id);
    if (entry == NULL) {
        fputs("{\"present\":false}", stdout);
        return true;
    }

    printf("{\"present\":true,\"uncompressed_bytes\":%" PRIu32
           ",\"stored_bytes\":%" PRIu32 ",\"compression\":%" PRIu32,
           entry->uncompressed_size, entry->stored_size, entry->compression);
    if (entry->uncompressed_size == 0u ||
        entry->uncompressed_size > MAP_PROBE_MAX_FILE_BYTES) {
        fputs(",\"decode_ok\":false,\"reason\":\"section_size_out_of_bounds\"}", stdout);
        return false;
    }

    uint8_t *decoded = (uint8_t *)malloc((size_t)entry->uncompressed_size);
    if (decoded == NULL) {
        fputs(",\"decode_ok\":false,\"reason\":\"allocation_failed\"}", stdout);
        return false;
    }

    size_t decoded_size = 0u;
    bool crc_matches = false;
    const bool decoded_ok = stronghold_map_directory_decode_section(
        file_data, file_size, directory_offset, directory, id,
        decoded, (size_t)entry->uncompressed_size, &decoded_size, &crc_matches);
    const uint8_t width = section_element_width(id);
    const bool valid = decoded_ok && decoded_size == entry->uncompressed_size &&
        crc_matches && decoded_size % width == 0u;

    printf(",\"decode_ok\":%s,\"decoded_bytes\":%" PRIuMAX
           ",\"crc_ok\":%s",
           valid ? "true" : "false", (uintmax_t)decoded_size,
           crc_matches ? "true" : "false");
    if (valid) {
        fputs(",\"stats\":", stdout);
        print_section_stats(decoded, decoded_size, width);
    }
    putchar('}');
    free(decoded);
    return valid;
}

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1] == NULL || argv[1][0] == '\0') {
        fputs("usage: map_corpus_probe <map-file>\n", stderr);
        return 2;
    }

    FILE *stream = fopen(argv[1], "rb");
    if (stream == NULL) {
        perror("fopen");
        return 2;
    }
    if (fseek(stream, 0, SEEK_END) != 0) {
        fclose(stream);
        return 2;
    }
    const long end = ftell(stream);
    if (end <= 0L || (unsigned long)end > MAP_PROBE_MAX_FILE_BYTES ||
        fseek(stream, 0, SEEK_SET) != 0) {
        fclose(stream);
        return 2;
    }

    const size_t file_size = (size_t)end;
    uint8_t *file_data = (uint8_t *)malloc(file_size);
    if (file_data == NULL) {
        fclose(stream);
        return 2;
    }
    const size_t received = fread(file_data, 1u, file_size, stream);
    const int read_error = ferror(stream);
    fclose(stream);
    if (received != file_size || read_error != 0) {
        free(file_data);
        return 2;
    }

    StrongholdMapContainer container = {0};
    if (!stronghold_map_container_parse(file_data, file_size, &container)) {
        free(file_data);
        return 1;
    }

    uint16_t map_size = 0u;
    const bool map_size_valid = stronghold_map_directory_get_map_size(
        file_data, file_size, container.directory_offset,
        &container.directory, &map_size);

    fputs("{\"file\":", stdout);
    json_string(argv[1]);
    printf(",\"file_bytes\":%zu,\"map_size_valid\":%s,\"map_size\":%u,"
           "\"section_count\":%" PRIu32 ",\"sections\":{",
           file_size, map_size_valid ? "true" : "false",
           (unsigned)map_size, container.directory.section_count);

    bool all_valid = map_size_valid;
    for (size_t i = 0u; i < sizeof(section_ids) / sizeof(section_ids[0]); ++i) {
        if (i != 0u)
            putchar(',');
        if (!probe_section(file_data, file_size, container.directory_offset,
                           &container.directory, section_ids[i]))
            all_valid = false;
    }
    fputs("},\"height_relation\":", stdout);
    if (!print_height_relation(file_data, file_size, container.directory_offset,
                               &container.directory))
        all_valid = false;
    fputs(",\"centered_bounds\":", stdout);
    if (!map_size_valid ||
        !print_centered_bounds_profile(
            file_data, file_size, container.directory_offset,
            &container.directory, map_size))
        all_valid = false;
    fputs("}\n", stdout);
    free(file_data);
    return all_valid ? 0 : 1;
}
