#include "gm1_decode.h"
#include "tgx_decode.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

static uint8_t *read_all(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL || fseek(f, 0, SEEK_END) != 0) {
        if (f != NULL) fclose(f);
        return NULL;
    }
    long n = ftell(f);
    if (n <= 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    uint8_t *p = (uint8_t *)malloc((size_t)n);
    if (p == NULL || fread(p, 1, (size_t)n, f) != (size_t)n) {
        free(p);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *size = (size_t)n;
    return p;
}

static uint32_t read_u32le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int probe_gm1(const char *path)
{
    size_t size = 0;
    uint8_t *data = read_all(path, &size);
    if (data == NULL) {
        printf("{\"kind\":\"gm1\",\"path\":\"%s\",\"status\":\"READ_FAIL\"}\n", path);
        return 1;
    }

    StrongholdGm1EntryInfo first = { 0 };
    if (!stronghold_gm1_get_entry_info(data, size, 0, &first)) {
        printf("{\"kind\":\"gm1\",\"path\":\"%s\",\"bytes\":%zu,\"status\":\"HEADER_FAIL\"}\n", path, size);
        free(data);
        return 1;
    }

    uint32_t table_ok = 0;
    for (uint32_t i = 0; i < first.entry_count; ++i) {
        StrongholdGm1EntryInfo entry = { 0 };
        if (!stronghold_gm1_get_entry_info(data, size, i, &entry))
            break;
        ++table_ok;
    }

    uint32_t decoded = 0;
    int decode_ok = table_ok == first.entry_count;
    if (decode_ok && first.data_type == 3u) {
        StrongholdGm1Tileset tiles = { 0 };
        StrongholdGm1TileCollections collections = { 0 };
        int tiles_ok = stronghold_gm1_decode_tiles(data, size, &tiles);
        if (tiles_ok) {
            decoded = tiles.tile_count;
            stronghold_gm1_tileset_free(&tiles);
        }
        int collections_ok = stronghold_gm1_decode_tile_collections(data, size, &collections);
        if (collections_ok) {
            stronghold_gm1_tile_collections_free(&collections);
        }
        decode_ok = tiles_ok && collections_ok;
    } else if (decode_ok) {
        for (uint32_t i = 0; i < first.entry_count; ++i) {
            StrongholdGm1Image image = { 0 };
            if (!stronghold_gm1_decode_image(data, size, i, &image)) {
                decode_ok = 0;
                break;
            }
            ++decoded;
            stronghold_gm1_image_free(&image);
        }
    }

    printf("{\"kind\":\"gm1\",\"path\":\"%s\",\"bytes\":%zu,\"entries\":%u,\"type\":%u,\"table_entries_ok\":%u,\"decoded_units\":%u,\"status\":\"%s\"}\n",
           path, size, first.entry_count, first.data_type, table_ok, decoded,
           decode_ok ? "PASS" : "DECODE_FAIL");
    free(data);
    return decode_ok ? 0 : 1;
}

static int probe_tgx(const char *path)
{
    size_t size = 0;
    uint8_t *data = read_all(path, &size);
    if (data == NULL || size < 8u) {
        printf("{\"kind\":\"tgx\",\"path\":\"%s\",\"status\":\"READ_OR_HEADER_FAIL\"}\n", path);
        free(data);
        return 1;
    }
    uint32_t width = read_u32le(data);
    uint32_t height = read_u32le(data + 4);
    if (width == 0u || height == 0u || width > 16384u || height > 16384u ||
        (uint64_t)width * height > 33554432u) {
        printf("{\"kind\":\"tgx\",\"path\":\"%s\",\"bytes\":%zu,\"width\":%u,\"height\":%u,\"status\":\"DIMENSION_REJECT\"}\n",
               path, size, width, height);
        free(data);
        return 1;
    }
    size_t rgba_size = (size_t)width * (size_t)height * 4u;
    uint8_t *rgba = (uint8_t *)malloc(rgba_size);
    int ok = rgba != NULL && stronghold_tgx_decode_file(
        data, size, NULL, 0, NULL, NULL, rgba, rgba_size);
    printf("{\"kind\":\"tgx\",\"path\":\"%s\",\"bytes\":%zu,\"width\":%u,\"height\":%u,\"status\":\"%s\"}\n",
           path, size, width, height, ok ? "PASS" : "DECODE_FAIL");
    free(rgba);
    free(data);
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: gm1_tgx_corpus_probe <gm1|tgx> <file>\n");
        return 2;
    }
    if (strcmp(argv[1], "gm1") == 0) return probe_gm1(argv[2]);
    if (strcmp(argv[1], "tgx") == 0) return probe_tgx(argv[2]);
    fprintf(stderr, "unknown asset kind: %s\n", argv[1]);
    return 2;
}
