#include "gm1_decode.h"
#include "tgx_decode.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: export_gm1_sprite_probe INPUT.gm1 OUTPUT_DIR\n");
        return 2;
    }

    uint8_t *file_data = NULL;
    size_t file_size = 0;
    if (!read_file(argv[1], &file_data, &file_size)) {
        fprintf(stderr, "INPUT_READ_FAIL: %s\n", argv[1]);
        return 2;
    }

    if (file_size < 88u + 5120u) {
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

    const size_t offsets_start = 88u + 5120u;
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
    if (manifest_length <= 0 ||
        (size_t)manifest_length >= sizeof(manifest_path)) {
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
        "direction,horizontal_offset,part_width,entry_size,rgba_bytes,status,file\n",
        manifest);

    bool all_ok = true;
    for (uint32_t index = 0u; index < count; ++index) {
        StrongholdGm1EntryInfo info;
        if (!stronghold_gm1_get_entry_info(
                file_data, file_size, index, &info) ||
            info.data_type != type) {
            all_ok = false;
            break;
        }

        uint8_t *rgba = NULL;
        size_t rgba_bytes = 0;
        bool ok = false;

        if (type == 5u) {
            StrongholdGm1Image image = { 0 };
            ok = stronghold_gm1_decode_image(
                file_data, file_size, index, &image);
            if (ok) {
                rgba = image.rgba;
                rgba_bytes = image.rgba_bytes;
                image.rgba = NULL;
            }
            stronghold_gm1_image_free(&image);
        } else {
            const size_t entry_offset = info.entry_offset;
            const size_t entry_size = info.entry_size;
            const size_t data_bytes = file_size - data_start;
            const uint64_t pixel_count =
                (uint64_t)info.width * (uint64_t)info.height;

            if (entry_size >= 512u &&
                entry_offset <= data_bytes &&
                entry_size <= data_bytes - entry_offset &&
                pixel_count > 0u &&
                pixel_count <= 16u * 1024u * 1024u &&
                pixel_count <= SIZE_MAX / 4u) {
                rgba_bytes = (size_t)pixel_count * 4u;
                rgba = (uint8_t *)calloc(1u, rgba_bytes);
                if (rgba != NULL) {
                    const size_t overlay_bytes = entry_size - 512u;
                    const uint8_t *payload =
                        file_data + data_start + entry_offset;
                    ok = overlay_bytes == 0u ||
                        stronghold_tgx_decode_rle(
                            payload + 512u, overlay_bytes,
                            info.width, info.height,
                            NULL, 0u, rgba, rgba_bytes);
                }
            }
        }

        if (ok) {
            ok = write_rgba(argv[2], index, rgba, rgba_bytes);
        }
        if (!ok) {
            all_ok = false;
        }

        fprintf(
            manifest,
            "%" PRIu32 ",%" PRIu32 ",%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,"
            "%" PRIu32 ",%zu,%s,%04" PRIu32 ".rgba\n",
            index, type,
            (unsigned)info.width, (unsigned)info.height,
            (unsigned)info.offset_x, (unsigned)info.offset_y,
            (unsigned)info.part, (unsigned)info.parts,
            (unsigned)info.tile_offset_y, (unsigned)info.direction,
            (unsigned)info.horizontal_offset, (unsigned)info.part_width,
            info.entry_size, rgba_bytes, ok ? "PASS" : "FAIL", index + 1u);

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

    printf(
        "GM1_SPRITE_PROBE_%s records=%" PRIu32 " type=%" PRIu32 "\n",
        all_ok ? "PASS" : "FAIL", count, type);
    free(file_data);
    return all_ok ? 0 : 1;
}
