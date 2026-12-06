#include "gm1_decode.h"
#include "tgx_decode.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    GM1_FIXED_HEADER_BYTES = 88u,
    GM1_PALETTE_BYTES = 5120u,
    GM1_TILE_PREFIX_BYTES = 512u,
    GM1_TILE_WIDTH = 30u,
    GM1_TILE_HEIGHT = 16u,
    GM1_TILE_RGBA_BYTES = 4u,
    GM1_MAX_DECODED_PIXELS = 16u * 1024u * 1024u
};

static const uint8_t diamond_row_widths[GM1_TILE_HEIGHT] = {
    2u, 6u, 10u, 14u, 18u, 22u, 26u, 30u,
    30u, 26u, 22u, 18u, 14u, 10u, 6u, 2u
};

static bool read_file(const char *path, uint8_t **bytes_out, size_t *size_out)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return false;
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return false;
    }
    const long length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return false;
    }
    uint8_t *bytes = (uint8_t *)malloc((size_t)length);
    if (bytes == NULL) {
        fclose(file);
        return false;
    }
    bool ok = fread(bytes, 1, (size_t)length, file) == (size_t)length;
    if (fclose(file) != 0)
        ok = false;
    if (!ok) {
        free(bytes);
        return false;
    }
    *bytes_out = bytes;
    *size_out = (size_t)length;
    return true;
}

static uint16_t read_u16le(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8));
}

static uint32_t read_u32le(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
        ((uint32_t)bytes[1] << 8) |
        ((uint32_t)bytes[2] << 16) |
        ((uint32_t)bytes[3] << 24);
}

static bool write_rgba(
    const char *directory,
    uint32_t index,
    const uint8_t *rgba,
    size_t rgba_bytes)
{
    char path[1024];
    const int length = snprintf(
        path, sizeof(path), "%s/%04" PRIu32 ".rgba", directory, index + 1u);
    if (length <= 0 || (size_t)length >= sizeof(path))
        return false;
    FILE *file = fopen(path, "wb");
    if (file == NULL)
        return false;
    bool ok = fwrite(rgba, 1, rgba_bytes, file) == rgba_bytes;
    if (fclose(file) != 0)
        ok = false;
    return ok;
}

/*
 * Export a TYPE_TILE record as the complete per-entry tile component:
 * the 512-byte RGB555 diamond prefix plus its RLE overlay. Earlier probe
 * versions exported only the overlay; that made part=0 records transparent
 * and biased multipart comparisons. This output is still research evidence,
 * not a runtime global-ID mapping.
 */
static bool decode_tile_component(
    const uint8_t *file_data,
    size_t file_size,
    size_t data_start,
    const StrongholdGm1EntryInfo *info,
    uint8_t **rgba_out,
    uint32_t *width_out,
    uint32_t *height_out,
    size_t *rgba_bytes_out)
{
    if (file_data == NULL || info == NULL || rgba_out == NULL ||
        width_out == NULL || height_out == NULL || rgba_bytes_out == NULL)
        return false;
    *rgba_out = NULL;
    *width_out = 0u;
    *height_out = 0u;
    *rgba_bytes_out = 0u;

    if (data_start > file_size)
        return false;
    const size_t data_bytes = file_size - data_start;
    const size_t entry_offset = info->entry_offset;
    const size_t entry_size = info->entry_size;
    if (entry_size < GM1_TILE_PREFIX_BYTES ||
        entry_offset > data_bytes || entry_size > data_bytes - entry_offset ||
        info->width == 0u || info->width > GM1_TILE_WIDTH ||
        info->parts == 0u || info->part >= info->parts ||
        info->direction > 3u || info->part_width > GM1_TILE_WIDTH)
        return false;

    const uint32_t width = info->width;
    const uint32_t height = (uint32_t)info->tile_offset_y + GM1_TILE_HEIGHT;
    const uint64_t pixel_count = (uint64_t)width * (uint64_t)height;
    if (height == 0u || height > 8192u || pixel_count == 0u ||
        pixel_count > GM1_MAX_DECODED_PIXELS ||
        pixel_count > SIZE_MAX / GM1_TILE_RGBA_BYTES)
        return false;

    const size_t rgba_bytes = (size_t)pixel_count * GM1_TILE_RGBA_BYTES;
    uint8_t *rgba = (uint8_t *)calloc(1u, rgba_bytes);
    if (rgba == NULL)
        return false;

    const uint8_t *payload = file_data + data_start + entry_offset;
    const size_t overlay_bytes = entry_size - GM1_TILE_PREFIX_BYTES;
    if (overlay_bytes != 0u) {
        const uint32_t shift_x = info->direction == 3u ? 14u : 0u;
        if (info->part_width == 0u ||
            shift_x >= width ||
            !stronghold_tgx_decode_rle_offset(
                payload + GM1_TILE_PREFIX_BYTES, overlay_bytes,
                width, height, shift_x, 0u, NULL, 0u, rgba, rgba_bytes)) {
            free(rgba);
            return false;
        }
    }

    /* Preserve the known Sourcehold order: overlay first, diamond prefix over it. */
    size_t cursor = 0u;
    for (uint32_t y = 0u; y < GM1_TILE_HEIGHT; ++y) {
        const uint32_t row_width = diamond_row_widths[y];
        const int32_t left = 15 - (int32_t)(row_width / 2u);
        const uint32_t dest_y = (uint32_t)info->tile_offset_y + y;
        for (uint32_t x = 0u; x < row_width; ++x) {
            const uint16_t pixel = read_u16le(payload + cursor);
            cursor += 2u;
            const int32_t dest_x_signed = left + (int32_t)x;
            if (dest_x_signed < 0 || (uint32_t)dest_x_signed >= width ||
                dest_y >= height)
                continue;
            const size_t dest =
                ((size_t)dest_y * width + (uint32_t)dest_x_signed) *
                GM1_TILE_RGBA_BYTES;
            rgba[dest + 0u] = (uint8_t)(((pixel >> 10) & 31u) << 3);
            rgba[dest + 1u] = (uint8_t)(((pixel >> 5) & 31u) << 3);
            rgba[dest + 2u] = (uint8_t)((pixel & 31u) << 3);
            rgba[dest + 3u] = 255u;
        }
    }
    if (cursor != GM1_TILE_PREFIX_BYTES) {
        free(rgba);
        return false;
    }

    *rgba_out = rgba;
    *width_out = width;
    *height_out = height;
    *rgba_bytes_out = rgba_bytes;
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: export_gm1_sprite_probe INPUT.gm1 OUTPUT_DIR\n");
        return 2;
    }

    uint8_t *file_data = NULL;
    size_t file_size = 0u;
    if (!read_file(argv[1], &file_data, &file_size)) {
        fprintf(stderr, "INPUT_READ_FAIL: %s\n", argv[1]);
        return 2;
    }
    if (file_size < GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES) {
        free(file_data);
        return 1;
    }

    const uint32_t count = read_u32le(file_data + 12u);
    const uint32_t type = read_u32le(file_data + 20u);
    if (count == 0u || count > 2048u || (type != 3u && type != 5u)) {
        fprintf(stderr, "UNSUPPORTED_GM1 count=%" PRIu32 " type=%" PRIu32 "\n",
            count, type);
        free(file_data);
        return 1;
    }

    const size_t offsets_start = GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES;
    const size_t sizes_start = offsets_start + (size_t)count * 4u;
    const size_t headers_start = sizes_start + (size_t)count * 4u;
    const size_t data_start = headers_start + (size_t)count * 16u;
    if (data_start > file_size) {
        free(file_data);
        return 1;
    }

    char manifest_path[1024];
    const int manifest_length = snprintf(
        manifest_path, sizeof(manifest_path), "%s/manifest.csv", argv[2]);
    if (manifest_length <= 0 || (size_t)manifest_length >= sizeof(manifest_path)) {
        free(file_data);
        return 2;
    }

    FILE *manifest = fopen(manifest_path, "wb");
    if (manifest == NULL) {
        free(file_data);
        return 2;
    }

    fputs(
        "index,type,width,height,offset_x,offset_y,part,parts,tile_offset_y,"
        "direction,horizontal_offset,part_width,decoded_width,decoded_height,"
        "entry_size,rgba_bytes,status,file\n",
        manifest);

    bool all_ok = true;
    for (uint32_t index = 0u; index < count; ++index) {
        StrongholdGm1EntryInfo info;
        if (!stronghold_gm1_get_entry_info(file_data, file_size, index, &info) ||
            info.data_type != type) {
            all_ok = false;
            break;
        }

        uint8_t *rgba = NULL;
        size_t rgba_bytes = 0u;
        uint32_t decoded_width = info.width;
        uint32_t decoded_height = info.height;
        bool ok = false;

        if (type == 5u) {
            StrongholdGm1Image image = { 0 };
            ok = stronghold_gm1_decode_image(file_data, file_size, index, &image);
            if (ok) {
                rgba = image.rgba;
                rgba_bytes = image.rgba_bytes;
                decoded_width = image.width;
                decoded_height = image.height;
                image.rgba = NULL;
            }
            stronghold_gm1_image_free(&image);
        } else {
            ok = decode_tile_component(
                file_data, file_size, data_start, &info,
                &rgba, &decoded_width, &decoded_height, &rgba_bytes);
        }

        if (ok)
            ok = write_rgba(argv[2], index, rgba, rgba_bytes);
        if (!ok)
            all_ok = false;

        fprintf(
            manifest,
            "%" PRIu32 ",%" PRIu32 ",%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,"
            "%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%zu,%s,%04" PRIu32 ".rgba\n",
            index, type,
            (unsigned)info.width, (unsigned)info.height,
            (unsigned)info.offset_x, (unsigned)info.offset_y,
            (unsigned)info.part, (unsigned)info.parts,
            (unsigned)info.tile_offset_y, (unsigned)info.direction,
            (unsigned)info.horizontal_offset, (unsigned)info.part_width,
            decoded_width, decoded_height, info.entry_size, rgba_bytes,
            ok ? "PASS" : "FAIL", index + 1u);

        free(rgba);
        if (!ok) {
            fprintf(
                stderr,
                "GM1_ENTRY_DECODE_FAIL index=%" PRIu32 " type=%" PRIu32
                " part=%u/%u size=%" PRIu32 "\n",
                index, type, (unsigned)info.part, (unsigned)info.parts,
                info.entry_size);
        }
    }

    if (fclose(manifest) != 0)
        all_ok = false;
    printf("GM1_SPRITE_PROBE_%s records=%" PRIu32 " type=%" PRIu32 "\n",
        all_ok ? "PASS" : "FAIL", count, type);
    free(file_data);
    return all_ok ? 0 : 1;
}
