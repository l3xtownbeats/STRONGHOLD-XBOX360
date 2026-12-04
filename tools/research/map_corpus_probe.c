#include "map_directory.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAP_PROBE_MAX_FILE_BYTES = 8 * 1024 * 1024 };
static const uint32_t section_ids[] = {1001u, 1036u, 1037u};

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
    free(decoded);

    const bool valid = decoded_ok && decoded_size == entry->uncompressed_size && crc_matches;
    printf(",\"decode_ok\":%s,\"decoded_bytes\":%" PRIuMAX
           ",\"crc_ok\":%s}", valid ? "true" : "false",
           (uintmax_t)decoded_size, crc_matches ? "true" : "false");
    return valid;
}

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1] == NULL || argv[1][0] == '\0') {
        fputs("usage: map_corpus_probe <map-file>\\n", stderr);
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
    fputs("}}\\n", stdout);
    free(file_data);
    return all_valid ? 0 : 1;
}
