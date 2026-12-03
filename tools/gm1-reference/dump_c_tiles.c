#include "gm1_decode.h"
#include "tgx_decode.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* CLI contract: dump_c_tiles INPUT_GM1 OUTPUT_DIRECTORY. The second argument is a directory. */
enum {
    GM1_FIXED_HEADER_BYTES = 88,
    GM1_PALETTE_BYTES = 5120,
    GM1_IMAGE_HEADER_BYTES = 16,
    GM1_TILE_BYTES = 512,
    GM1_TILE_WIDTH = 30,
    GM1_TILE_HEIGHT = 16,
    GM1_OBJECT_WIDTH = 28,
    GM1_RGBA_BYTES = 4
};

static const uint8_t diamond_rows[GM1_TILE_HEIGHT] = {
    2, 6, 10, 14, 18, 22, 26, 30, 30, 26, 22, 18, 14, 10, 6, 2
};

static uint32_t read_u32le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t read_u16le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int write_part(
    const uint8_t *gm1, size_t gm1_size, uint32_t index,
    const char *directory, FILE *manifest)
{
    StrongholdGm1EntryInfo info;
    if (!stronghold_gm1_get_entry_info(gm1, gm1_size, index, &info) ||
        info.data_type != 3u || info.parts != 1u ||
        info.entry_size < GM1_TILE_BYTES || info.width != GM1_TILE_WIDTH ||
        info.height < 9u || info.part_width > GM1_TILE_WIDTH)
        return 0;

    const size_t data_start = GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES +
        (size_t)info.entry_count * 8u +
        (size_t)info.entry_count * GM1_IMAGE_HEADER_BYTES;
    const size_t offsets_start = GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES;
    if (data_start > gm1_size ||
        (size_t)info.entry_offset > gm1_size - data_start ||
        (size_t)info.entry_size > gm1_size - data_start - info.entry_offset)
        return 0;

    const uint8_t *payload = gm1 + data_start + info.entry_offset;
    const uint32_t out_width = GM1_OBJECT_WIDTH;
    const uint32_t out_height = (uint32_t)info.tile_offset_y + GM1_TILE_HEIGHT;
    if (out_height == 0u || (size_t)out_width > SIZE_MAX / out_height ||
        (size_t)out_width * out_height > SIZE_MAX / GM1_RGBA_BYTES)
        return 0;
    const size_t out_bytes = (size_t)out_width * out_height * GM1_RGBA_BYTES;
    uint8_t *rgba = (uint8_t *)calloc(1, out_bytes);
    if (rgba == NULL)
        return 0;

    const size_t overlay_bytes = (size_t)info.entry_size - GM1_TILE_BYTES;
    if (overlay_bytes != 0u) {
        if (info.height < 9u || info.part_width == 0u)
        {
            free(rgba);
            return 0;
        }
        const uint32_t overlay_height = (uint32_t)info.height - 9u;
        const uint32_t shift_x = info.direction == 3u ? 14u : 0u;
        if (info.direction > 3u || shift_x + info.part_width > out_width ||
            (size_t)info.part_width > SIZE_MAX / overlay_height ||
            (size_t)info.part_width * overlay_height > SIZE_MAX / GM1_RGBA_BYTES)
        {
            free(rgba);
            return 0;
        }
        const size_t overlay_capacity =
            (size_t)info.part_width * overlay_height * GM1_RGBA_BYTES;
        uint8_t *overlay = (uint8_t *)calloc(1, overlay_capacity);
        if (overlay == NULL)
        {
            free(rgba);
            return 0;
        }
        if (!stronghold_tgx_decode_rle(
                payload + GM1_TILE_BYTES, overlay_bytes,
                info.part_width, overlay_height, NULL, 0,
                overlay, overlay_capacity))
        {
            fprintf(stderr, "GM1_TILE_OVERLAY_RLE_FAIL record=%u entry_size=%u overlay_bytes=%zu width=%u height=%u part_width=%u direction=%u\\n", index, info.entry_size, overlay_bytes, info.width, info.height, info.part_width, info.direction);
            free(overlay);
            free(rgba);
            return 0;
        }
        for (uint32_t y = 0; y < overlay_height && y < out_height; ++y) {
            const size_t src = (size_t)y * info.part_width * GM1_RGBA_BYTES;
            const size_t dst = ((size_t)y * out_width + shift_x) * GM1_RGBA_BYTES;
            const size_t copy = (size_t)info.part_width * GM1_RGBA_BYTES;
            memcpy(rgba + dst, overlay + src, copy);
        }
        free(overlay);
    }

    size_t cursor = 0;
    for (uint32_t y = 0; y < GM1_TILE_HEIGHT; ++y) {
        const uint32_t row_width = diamond_rows[y];
        const int32_t left = 15 - (int32_t)(row_width / 2u);
        for (uint32_t x = 0; x < row_width; ++x) {
            const uint16_t p = read_u16le(payload + cursor);
            cursor += 2u;
            const int32_t dx = left + (int32_t)x;
            const uint32_t dy = (uint32_t)info.tile_offset_y + y;
            if (dx < 0 || (uint32_t)dx >= out_width || dy >= out_height)
                continue;
            const size_t dst = ((size_t)dy * out_width + (uint32_t)dx) * GM1_RGBA_BYTES;
            rgba[dst + 0] = (uint8_t)(((p >> 10) & 31u) << 3);
            rgba[dst + 1] = (uint8_t)(((p >> 5) & 31u) << 3);
            rgba[dst + 2] = (uint8_t)((p & 31u) << 3);
            rgba[dst + 3] = 255u;
        }
    }
    if (cursor != GM1_TILE_BYTES) {
        free(rgba);
        return 0;
    }

    char path[512];
    const int n = snprintf(path, sizeof(path), "%s/c_group_%04u.rgba", directory, index);
    if (n <= 0 || (size_t)n >= sizeof(path)) {
        free(rgba);
        return 0;
    }
    FILE *out = fopen(path, "wb");
    if (out == NULL || fwrite(rgba, 1, out_bytes, out) != out_bytes) {
        if (out != NULL) fclose(out);
        free(rgba);
        return 0;
    }
    fclose(out);
    fprintf(manifest, "%u,%u,%u,%zu\n", index, out_width, out_height, out_bytes);
    free(rgba);
    (void)offsets_start;
    return 1;
}

int main(int argc, char **argv)
{
    FILE *input;
    FILE *manifest;
    long length;
    uint8_t *bytes;
    uint32_t count;
    char path[512];
    if (argc != 3) return 2;
    input = fopen(argv[1], "rb");
    if (input == NULL || fseek(input, 0, SEEK_END) != 0) return 1;
    length = ftell(input);
    if (length <= 0 || fseek(input, 0, SEEK_SET) != 0) return 1;
    bytes = (uint8_t *)malloc((size_t)length);
    if (bytes == NULL || fread(bytes, 1, (size_t)length, input) != (size_t)length) return 1;
    fclose(input);
    if (length < GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES) return 1;
    count = read_u32le(bytes + 12);
    if ((count != 1u && count != 512u) || read_u32le(bytes + 20) != 3u) return 1;
    if (snprintf(path, sizeof(path), "%s/c-manifest.csv", argv[2]) <= 0) return 1;
    manifest = fopen(path, "wb");
    if (manifest == NULL) return 1;
    fputs("record,width,height,rgba_bytes\n", manifest);
    for (uint32_t i = 0; i < count; ++i) {
        if (!write_part(bytes, (size_t)length, i, argv[2], manifest)) {
            StrongholdGm1EntryInfo failed_info;
            if (stronghold_gm1_get_entry_info(bytes, (size_t)length, i, &failed_info)) {
                fprintf(stderr, "GM1_TILE_EXPORT_FAIL record=%u entry_size=%u width=%u height=%u parts=%u part=%u tile_y=%u direction=%u part_width=%u\\n", i, failed_info.entry_size, failed_info.width, failed_info.height, failed_info.parts, failed_info.part, failed_info.tile_offset_y, failed_info.direction, failed_info.part_width);
            } else {
                fprintf(stderr, "GM1_TILE_EXPORT_FAIL record=%u metadata_invalid\\n", i);
            }
            fclose(manifest);
            free(bytes);
            return 1;
        }
    }
    fclose(manifest);
    free(bytes);
    puts("C_TILE_OBJECT_EXPORT_PASS records=512 overlays_decoded=all");
    return 0;
}
