#include "map_directory.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAP_PROBE_MAX_FILE_BYTES = 8 * 1024 * 1024 };
static const uint32_t section_ids[] = {1001u, 1005u, 1036u, 1037u, 1045u, 1049u};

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
    return (id == 1005u || id == 1037u || id == 1045u || id == 1049u) ? 1u : 2u;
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
    fputs("}\n", stdout);
    free(file_data);
    return all_valid ? 0 : 1;
}
