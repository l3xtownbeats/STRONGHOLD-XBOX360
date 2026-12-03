#include "map_directory.h"
#include "map_tiles.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_MAP_FILE_BYTES = 64 * 1024 * 1024,
    MAX_SECTION_BYTES = 8 * 1024 * 1024
};

static uint8_t *read_file(const char *path, size_t *size)
{
    *size = 0u;
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return NULL;
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    const long length = ftell(file);
    if (length <= 0 || (unsigned long)length > MAX_MAP_FILE_BYTES ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    uint8_t *data = (uint8_t *)malloc((size_t)length);
    if (data == NULL) {
        fclose(file);
        return NULL;
    }
    if (fread(data, 1u, (size_t)length, file) != (size_t)length) {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *size = (size_t)length;
    return data;
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void dump_container_header(const uint8_t *p, size_t n)
{
    if (n < 20u) return;
    const uint32_t preview = rd32(p + 4u);
    printf("  header magic=%08x preview_size=%u preview_raw=%u preview_comp=%u preview_crc=%08x\\n",
           rd32(p), preview, rd32(p + 8u), rd32(p + 12u), rd32(p + 16u));
    size_t at = 8u + preview;
    if (at > n || n - at < 24u) { printf("  desc offset out of range: %zu\\n", at); return; }
    printf("  desc@%zu size=%u flags=%u index=%u raw=%u comp=%u crc=%08x\\n",
           at, rd32(p+at), rd32(p+at+4u), rd32(p+at+8u),
           rd32(p+at+12u), rd32(p+at+16u), rd32(p+at+20u));
    uint32_t comp=rd32(p+at+16u);
    at += 24u + (size_t)comp;
    for (unsigned i=0;i<4u;i++) {
        if (at > n || n-at < 4u) { printf("  U%u length prefix out of range at %zu\\n",i+1u,at); return; }
        uint32_t z=rd32(p+at);
        printf("  U%u@%zu len=%u\\n",i+1u,at,z);
        if ((size_t)z > n-at-4u) { printf("  U%u payload out of range\\n",i+1u); return; }
        at += 4u+(size_t)z;
    }
    if (at <= n && n-at >= 8u)
        printf("  reserved@%zu=%08x directory@%zu size=%u data=%u count=%u\\n",
               at,rd32(p+at),at+4u,rd32(p+at+4u),rd32(p+at+8u),rd32(p+at+12u));
}

static int inspect_map(const char *path)
{
    size_t file_size = 0u;
    uint8_t *file_data = read_file(path, &file_size);
    if (file_data == NULL) {
        fprintf(stderr, "FAIL read: %s\n", path);
        return 1;
    }

    StrongholdMapContainer container = { 0 };
    if (!stronghold_map_container_parse(file_data, file_size, &container)) {
        fprintf(stderr, "FAIL container: %s (%zu bytes)\n", path, file_size);
        dump_container_header(file_data, file_size);
        free(file_data);
        return 1;
    }

    static const struct {
        uint32_t id;
        uint8_t width;
    } layers[] = {
        { 1001u, 2u }, { 1002u, 2u }, { 1003u, 4u }, { 1004u, 2u },
        { 1005u, 1u }, { 1006u, 1u }, { 1008u, 2u }
    };

    unsigned valid_layers = 0u;
    unsigned present_layers = 0u;
    printf("MAP %s: %zu bytes, %u sections, %u slots\n",
           path, file_size,
           (unsigned)container.directory.section_count,
           (unsigned)container.directory.slot_count);

    for (size_t i = 0; i < sizeof(layers) / sizeof(layers[0]); ++i) {
        const StrongholdMapSectionInfo *entry = NULL;
        for (uint32_t j = 0; j < container.directory.section_count; ++j) {
            if (container.directory.sections[j].id == layers[i].id) {
                entry = &container.directory.sections[j];
                break;
            }
        }
        if (entry == NULL)
            continue;
        ++present_layers;
        if (entry->uncompressed_size > MAX_SECTION_BYTES) {
            printf("  section %u: SKIP output cap (%u bytes)\n",
                   (unsigned)entry->id, (unsigned)entry->uncompressed_size);
            continue;
        }

        uint8_t *decoded = (uint8_t *)malloc((size_t)entry->uncompressed_size);
        if (decoded == NULL) {
            free(file_data);
            return 1;
        }
        size_t decoded_size = 0u;
        bool crc_matches = false;
        const bool ok = stronghold_map_directory_decode_section(
            file_data, file_size, container.directory_offset,
            &container.directory, entry->id,
            decoded, (size_t)entry->uncompressed_size,
            &decoded_size, &crc_matches);
        StrongholdMapTileLayer layer = { 0 };
        const bool typed = ok && stronghold_map_tile_layer_init(
            decoded, decoded_size, layers[i].width, &layer);
        printf("  section %u: %s, stored=%u unpacked=%u width=%u crc=%s\n",
               (unsigned)entry->id,
               typed ? "PASS 80400 entries" : (ok ? "SIZE/TYPE MISMATCH" : "DECODE FAIL"),
               (unsigned)entry->stored_size,
               (unsigned)decoded_size,
               (unsigned)layers[i].width,
               entry->compression == 0u ? "raw" : (crc_matches ? "valid" : "bad"));
        if (typed)
            ++valid_layers;
        free(decoded);
    }

    printf("  typed layers: %u/%u present\n", valid_layers, present_layers);
    free(file_data);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: inspect_stronghold_maps <map> [map ...]\n");
        return 2;
    }
    int failures = 0;
    for (int i = 1; i < argc; ++i)
        failures += inspect_map(argv[i]);
    return failures == 0 ? 0 : 1;
}
