#include "gm1_decode.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static uint8_t *read_file(const char *path, size_t *size_out)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL || fseek(file, 0, SEEK_END) != 0) {
        if (file != NULL) fclose(file);
        return NULL;
    }
    long length = ftell(file);
    if (length <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    uint8_t *bytes = (uint8_t *)malloc((size_t)length);
    if (bytes == NULL || fread(bytes, 1, (size_t)length, file) != (size_t)length) {
        free(bytes);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *size_out = (size_t)length;
    return bytes;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: dump_c_misc1 INPUT_GM1 OUTPUT_DIRECTORY\n");
        return 2;
    }

    size_t file_size = 0;
    uint8_t *file_data = read_file(argv[1], &file_size);
    if (file_data == NULL) {
        fprintf(stderr, "GM1_READ_FAIL\n");
        return 1;
    }

    StrongholdGm1EntryInfo first = { 0 };
    if (!stronghold_gm1_get_entry_info(file_data, file_size, 0u, &first) ||
        first.data_type != 5u || first.entry_count == 0u ||
        first.entry_count > 2048u) {
        fprintf(stderr, "GM1_EXPECTED_TYPE5_FAIL\n");
        free(file_data);
        return 1;
    }

    char manifest_path[1024];
    int path_length = snprintf(manifest_path, sizeof(manifest_path),
        "%s/manifest.csv", argv[2]);
    if (path_length <= 0 || (size_t)path_length >= sizeof(manifest_path)) {
        free(file_data);
        return 1;
    }

    FILE *manifest = fopen(manifest_path, "wb");
    if (manifest == NULL) {
        free(file_data);
        return 1;
    }
    fputs("record,width,height,offset_x,offset_y,part,parts,tile_offset_y,direction,horizontal_offset,part_width,color,entry_offset,entry_size,rgba_bytes\n",
        manifest);

    for (uint32_t index = 0u; index < first.entry_count; ++index) {
        StrongholdGm1EntryInfo info = { 0 };
        StrongholdGm1Image image = { 0 };
        if (!stronghold_gm1_get_entry_info(file_data, file_size, index, &info) ||
            info.data_type != 5u || info.entry_count != first.entry_count ||
            !stronghold_gm1_decode_image(file_data, file_size, index, &image) ||
            image.rgba == NULL || image.width != info.width ||
            image.height != info.height) {
            fprintf(stderr, "GM1_TYPE5_DECODE_FAIL record=%u\n", index);
            stronghold_gm1_image_free(&image);
            fclose(manifest);
            free(file_data);
            return 1;
        }

        char output_path[1024];
        path_length = snprintf(output_path, sizeof(output_path),
            "%s/record_%04u.rgba", argv[2], index);
        if (path_length <= 0 || (size_t)path_length >= sizeof(output_path)) {
            stronghold_gm1_image_free(&image);
            fclose(manifest);
            free(file_data);
            return 1;
        }
        FILE *out = fopen(output_path, "wb");
        if (out == NULL ||
            fwrite(image.rgba, 1u, image.rgba_bytes, out) != image.rgba_bytes) {
            if (out != NULL) fclose(out);
            stronghold_gm1_image_free(&image);
            fclose(manifest);
            free(file_data);
            return 1;
        }
        fclose(out);

        fprintf(manifest,
            "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%zu\n",
            index, info.width, info.height, info.offset_x, info.offset_y,
            info.part, info.parts, info.tile_offset_y, info.direction,
            info.horizontal_offset, info.part_width, info.color,
            info.entry_offset, info.entry_size, image.rgba_bytes);
        stronghold_gm1_image_free(&image);
    }

    fclose(manifest);
    free(file_data);
    printf("C_MISC1_EXPORT_PASS records=%u\n", first.entry_count);
    return 0;
}
