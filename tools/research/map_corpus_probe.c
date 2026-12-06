#include "map_directory.h"
#include "map_section_stats.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAP_PROBE_MAX_FILE_BYTES = 8 * 1024 * 1024 };
static const uint32_t section_ids[] = {
    1001u, 1002u, 1003u, 1036u, 1037u
};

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
    if (id == 1003u)
        return 4u;
    if (id == 1037u)
        return 1u;
    if (id == 1001u || id == 1002u || id == 1036u)
        return 2u;
    return 0u;
}

static bool print_section_stats(const uint8_t *data, size_t byte_count,
                                 uint8_t width)
{
    StrongholdMapSectionStats stats;
    if (stronghold_map_section_stats(data, byte_count, width, &stats) !=
        STRONGHOLD_MAP_STATS_OK)
        return false;

    printf("{\"element_width\":%u,\"element_count\":%u,"
           "\"min\":%" PRIu32 ",\"max\":%" PRIu32
           ",\"zero_count\":%" PRIu32 ",\"distinct_count\":%" PRIu32
           ",\"sum\":%" PRIu64 ",\"gt255\":%" PRIu32
           ",\"ge512\":%" PRIu32,
           (unsigned)stats.element_width, (unsigned)stats.element_count,
           stats.minimum, stats.maximum, stats.zero_count,
           stats.distinct_count, stats.sum, stats.greater_than_255,
           stats.greater_equal_512);

    fputs(",\"bit_ones\":[", stdout);
    const uint32_t bit_count = (uint32_t)width * 8u;
    for (uint32_t bit = 0u; bit < bit_count; ++bit) {
        if (bit != 0u)
            putchar(',');
        printf("%" PRIu32, stats.bit_one_counts[bit]);
    }
    putchar(']');

    if (stats.has_u8_histogram) {
        fputs(",\"histogram\":[", stdout);
        for (size_t i = 0u; i < 256u; ++i) {
            if (i != 0u)
                putchar(',');
            printf("%" PRIu32, stats.histogram[i]);
        }
        putchar(']');
    }
    putchar('}');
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
    const uint8_t width = section_element_width(id);
    const uint32_t expected_bytes = 80400u * (uint32_t)width;
    if (width == 0u || entry->uncompressed_size != expected_bytes) {
        fputs(",\"decode_ok\":false,\"reason\":\"unverified_section_schema\"}", stdout);
        return false;
    }
    if (entry->uncompressed_size > MAP_PROBE_MAX_FILE_BYTES) {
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
    const bool valid = decoded_ok &&
        decoded_size == entry->uncompressed_size && crc_matches &&
        decoded_size % width == 0u;

    printf(",\"decode_ok\":%s,\"decoded_bytes\":%" PRIuMAX
           ",\"crc_ok\":%s",
           valid ? "true" : "false", (uintmax_t)decoded_size,
           crc_matches ? "true" : "false");
    bool stats_ok = false;
    if (valid) {
        fputs(",\"stats\":", stdout);
        stats_ok = print_section_stats(decoded, decoded_size, width);
        if (!stats_ok)
            fputs("null", stdout);
    }
    putchar('}');
    free(decoded);
    return valid && stats_ok;
}

int main(int argc, char **argv)
{
    const bool dump_section_1002 = argc == 4 &&
        argv[2] != NULL && strcmp(argv[2], "--dump-section-1002") == 0 &&
        argv[3] != NULL && argv[3][0] != '\0';
    const bool dump_preview = argc == 4 &&
        argv[2] != NULL && strcmp(argv[2], "--dump-preview") == 0 &&
        argv[3] != NULL && argv[3][0] != '\0';
    if ((argc != 2 && !dump_section_1002 && !dump_preview) ||
        argv[1] == NULL || argv[1][0] == '\0') {
        fputs("usage: map_corpus_probe <map-file> [--dump-section-1002 <output-file> | --dump-preview <output-file>]\n", stderr);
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

    if (dump_preview) {
        if (container.preview_uncompressed_size == 0u ||
            container.preview_uncompressed_size > MAP_PROBE_MAX_FILE_BYTES) {
            fputs("preview size is outside the audited output bound\n", stderr);
            free(file_data);
            return 1;
        }
        const size_t preview_capacity = container.preview_uncompressed_size;
        uint8_t *preview = (uint8_t *)malloc(preview_capacity);
        if (preview == NULL) {
            free(file_data);
            return 2;
        }
        size_t preview_size = 0u;
        bool crc_matches = false;
        const bool valid = stronghold_map_container_decode_preview(
            file_data, file_size, &container, preview, preview_capacity,
            &preview_size, &crc_matches);
        if (!valid || !crc_matches || preview_size != preview_capacity) {
            fputs("preview decode/CRC validation failed\n", stderr);
            free(preview);
            free(file_data);
            return 1;
        }
        FILE *output = fopen(argv[3], "wb");
        if (output == NULL) {
            perror("fopen preview output");
            free(preview);
            free(file_data);
            return 2;
        }
        const size_t written = fwrite(preview, 1u, preview_size, output);
        const int close_status = fclose(output);
        free(preview);
        free(file_data);
        if (written != preview_size || close_status != 0) {
            fputs("preview output write failed\n", stderr);
            return 2;
        }
        fprintf(stderr, "preview bytes=%zu crc=PASS output=%s\n", preview_size, argv[3]);
        return 0;
    }

    if (dump_section_1002) {
        const StrongholdMapSectionInfo *entry =
            find_section(&container.directory, 1002u);
        if (entry == NULL || entry->uncompressed_size != 160800u) {
            fputs("section 1002 missing or has an unverified size\n", stderr);
            free(file_data);
            return 1;
        }
        uint8_t *decoded = (uint8_t *)malloc(160800u);
        if (decoded == NULL) {
            free(file_data);
            return 2;
        }
        size_t decoded_size = 0u;
        bool crc_matches = false;
        const bool valid = stronghold_map_directory_decode_section(
            file_data, file_size, container.directory_offset,
            &container.directory, 1002u, decoded, 160800u,
            &decoded_size, &crc_matches) &&
            decoded_size == 160800u && crc_matches;
        if (!valid) {
            fputs("section 1002 decode/CRC validation failed\n", stderr);
            free(decoded);
            free(file_data);
            return 1;
        }
        FILE *output = fopen(argv[3], "wb");
        if (output == NULL) {
            perror("fopen output");
            free(decoded);
            free(file_data);
            return 2;
        }
        const size_t written = fwrite(decoded, 1u, decoded_size, output);
        const int close_status = fclose(output);
        free(decoded);
        free(file_data);
        if (written != decoded_size || close_status != 0) {
            fputs("section 1002 output write failed\n", stderr);
            return 2;
        }
        fprintf(stderr,
                "section=1002 bytes=%zu element_width=2 elements=80400 crc=PASS output=%s\n",
                decoded_size, argv[3]);
        return 0;
    }

    fputs("{\"file\":", stdout);
    json_string(argv[1]);
    printf(",\"file_bytes\":%zu,\"section_count\":%" PRIu32 ",\"sections\":{",
           file_size, container.directory.section_count);

    bool all_valid = true;
    for (size_t i = 0u; i < sizeof(section_ids) / sizeof(section_ids[0]); ++i) {
        if (i != 0u)
            putchar(',');
        if (!probe_section(file_data, file_size, container.directory_offset,
                           &container.directory, section_ids[i]))
            all_valid = false;
    }
    fputs("}}\n", stdout);
    free(file_data);
    return all_valid ? 0 : 1;
}
