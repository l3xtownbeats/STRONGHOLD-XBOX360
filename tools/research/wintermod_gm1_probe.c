/* Host-only structural/decode probe for the pinned WinterMod GM1/TGX corpus. */
#include "gm1_decode.h"
#include "tgx_decode.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_SOURCE_BYTES = 16 * 1024 * 1024, MAX_DECODE_BYTES = 64 * 1024 * 1024 };

static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t *read_file(const char *path, size_t *size_out)
{
    *size_out = 0u;
    FILE *stream = fopen(path, "rb");
    if (stream == NULL)
        return NULL;
    if (fseek(stream, 0, SEEK_END) != 0) {
        fclose(stream);
        return NULL;
    }
    const long end = ftell(stream);
    if (end <= 0L || (unsigned long)end > MAX_SOURCE_BYTES ||
        fseek(stream, 0, SEEK_SET) != 0) {
        fclose(stream);
        return NULL;
    }
    const size_t bytes = (size_t)end;
    uint8_t *data = (uint8_t *)malloc(bytes);
    if (data == NULL) {
        fclose(stream);
        return NULL;
    }
    const size_t received = fread(data, 1u, bytes, stream);
    const int error = ferror(stream);
    fclose(stream);
    if (received != bytes || error != 0) {
        free(data);
        return NULL;
    }
    *size_out = bytes;
    return data;
}

static int probe_gm1(const char *path, const uint8_t *data, size_t size)
{
    StrongholdGm1EntryInfo first = {0};
    if (!stronghold_gm1_get_entry_info(data, size, 0u, &first)) {
        printf("{\"path\":\"%s\",\"kind\":\"gm1\",\"metadata_ok\":false}\n", path);
        return 1;
    }

    uint32_t metadata_ok = 1u;
    uint64_t total_pixels = 0u;
    for (uint32_t i = 0u; i < first.entry_count; ++i) {
        StrongholdGm1EntryInfo info = {0};
        if (!stronghold_gm1_get_entry_info(data, size, i, &info)) {
            metadata_ok = 0u;
            break;
        }
        total_pixels += (uint64_t)info.width * (uint64_t)info.height;
    }

    uint32_t decoded_entries = 0u;
    uint32_t decode_failures = 0u;
    uint32_t tile_records = 0u;
    uint32_t tile_groups = 0u;
    uint32_t tile_decode_ok = 0u;
    uint32_t type5_skipped = 0u;
    uint32_t first_decode_failure = UINT32_MAX;
    StrongholdGm1EntryInfo first_failure_info = {0};

    if (metadata_ok != 0u && first.data_type == 3u) {
        StrongholdGm1Tileset tiles = {0};
        if (stronghold_gm1_decode_tiles(data, size, &tiles)) {
            tile_records = tiles.tile_count;
            decoded_entries += tiles.tile_count;
        } else {
            ++decode_failures;
        }
        stronghold_gm1_tileset_free(&tiles);

        StrongholdGm1TileCollections collections = {0};
        if (stronghold_gm1_decode_tile_collections(data, size, &collections)) {
            tile_groups = collections.collection_count;
            tile_decode_ok = 1u;
        } else {
            ++decode_failures;
        }
        stronghold_gm1_tile_collections_free(&collections);
    } else if (metadata_ok != 0u) {
        for (uint32_t i = 0u; i < first.entry_count; ++i) {
            StrongholdGm1Image image = {0};
            if (stronghold_gm1_decode_image(data, size, i, &image)) {
                ++decoded_entries;
            } else {
                ++decode_failures;
                if (first_decode_failure == UINT32_MAX) {
                    first_decode_failure = i;
                    (void)stronghold_gm1_get_entry_info(data, size, i, &first_failure_info);
                }
            }
            stronghold_gm1_image_free(&image);
        }
    }

    printf(
        "{\"path\":\"%s\",\"kind\":\"gm1\",\"bytes\":%zu,"
        "\"data_type\":%u,\"entries\":%u,\"metadata_ok\":%s,"
        "\"total_entry_pixels\":%" PRIu64 ",\"decoded_entries\":%u,"
        "\"decode_failures\":%u,\"type5_entries_skipped\":%u,"
        "\"first_decode_failure\":%u,\"failure_offset\":%u,"
        "\"failure_entry_size\":%u,\"failure_required_rgb555_bytes\":%u,"
        "\"failure_width\":%u,\"failure_height\":%u,"
        "\"failure_part\":%u,\"failure_parts\":%u,"
        "\"tile_records\":%u,\"tile_groups\":%u,\"tile_decode_ok\":%s}\n",
        path, size, (unsigned)first.data_type, (unsigned)first.entry_count,
        metadata_ok != 0u ? "true" : "false", total_pixels,
        (unsigned)decoded_entries, (unsigned)decode_failures,
        (unsigned)type5_skipped, (unsigned)first_decode_failure,
        (unsigned)first_failure_info.entry_offset, (unsigned)first_failure_info.entry_size,
        (unsigned)((uint32_t)first_failure_info.width * (uint32_t)first_failure_info.height * 2u),
        (unsigned)first_failure_info.width, (unsigned)first_failure_info.height,
        (unsigned)first_failure_info.part, (unsigned)first_failure_info.parts,
        (unsigned)tile_records, (unsigned)tile_groups,
        tile_decode_ok != 0u ? "true" : "false");
    return metadata_ok != 0u ? 0 : 1;
}

static int probe_tgx(const char *path, const uint8_t *data, size_t size)
{
    if (size < 8u) {
        printf("{\"path\":\"%s\",\"kind\":\"tgx\",\"metadata_ok\":false}\n", path);
        return 1;
    }
    const uint32_t width = read_u32_le(data);
    const uint32_t height = read_u32_le(data + 4u);
    const uint64_t rgba64 = (uint64_t)width * (uint64_t)height * 4u;
    if (width == 0u || height == 0u || rgba64 == 0u ||
        rgba64 > MAX_DECODE_BYTES) {
        printf("{\"path\":\"%s\",\"kind\":\"tgx\",\"metadata_ok\":false,"
               "\"width\":%u,\"height\":%u}\n",
               path, (unsigned)width, (unsigned)height);
        return 1;
    }

    uint8_t *rgba = (uint8_t *)malloc((size_t)rgba64);
    if (rgba == NULL)
        return 1;
    uint32_t decoded_width = 0u;
    uint32_t decoded_height = 0u;
    const bool decoded = stronghold_tgx_decode_file(
        data, size, NULL, 0u, &decoded_width, &decoded_height,
        rgba, (size_t)rgba64);
    free(rgba);

    printf(
        "{\"path\":\"%s\",\"kind\":\"tgx\",\"bytes\":%zu,"
        "\"width\":%u,\"height\":%u,\"metadata_ok\":true,"
        "\"decode_ok\":%s}\n",
        path, size, (unsigned)width, (unsigned)height,
        decoded && decoded_width == width && decoded_height == height
            ? "true" : "false");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fputs("usage: wintermod_gm1_probe <gm1-or-tgx> [...]\n", stderr);
        return 2;
    }

    uint32_t files = 0u;
    uint32_t metadata_failures = 0u;
    for (int i = 1; i < argc; ++i) {
        size_t size = 0u;
        uint8_t *data = read_file(argv[i], &size);
        if (data == NULL) {
            fprintf(stderr, "WINTERMOD_READ_FAIL path=%s\n", argv[i]);
            ++metadata_failures;
            continue;
        }

        const size_t path_length = strlen(argv[i]);
        const bool is_gm1 = path_length >= 4u &&
            strcmp(argv[i] + path_length - 4u, ".gm1") == 0;
        const int result = is_gm1
            ? probe_gm1(argv[i], data, size)
            : probe_tgx(argv[i], data, size);
        if (result != 0)
            ++metadata_failures;
        ++files;
        free(data);
    }

    fprintf(stderr,
        "WINTERMOD_NATIVE_PROBE files=%u metadata_failures=%u\n",
        (unsigned)files, (unsigned)metadata_failures);
    return metadata_failures == 0u ? 0 : 1;
}
