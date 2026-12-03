#include "tgx_decode.h"

#include <stdio.h>
#include <stdlib.h>

enum { MAX_TGX_PIXELS = 8 * 1024 * 1024, RGBA_BYTES = 4 };

int main(int argc, char **argv)
{
    FILE *input;
    FILE *output;
    long length;
    uint8_t *source;
    uint8_t *rgba;
    uint32_t width = 0;
    uint32_t height = 0;

    if (argc != 3)
        return 2;
    input = fopen(argv[1], "rb");
    if (input == NULL || fseek(input, 0, SEEK_END) != 0)
        return 1;
    length = ftell(input);
    if (length < 8 || fseek(input, 0, SEEK_SET) != 0)
        return 1;
    source = (uint8_t *)malloc((size_t)length);
    if (source == NULL || fread(source, 1, (size_t)length, input) != (size_t)length)
        return 1;
    fclose(input);

    const uint32_t header_width =
        (uint32_t)source[0] | ((uint32_t)source[1] << 8) |
        ((uint32_t)source[2] << 16) | ((uint32_t)source[3] << 24);
    const uint32_t header_height =
        (uint32_t)source[4] | ((uint32_t)source[5] << 8) |
        ((uint32_t)source[6] << 16) | ((uint32_t)source[7] << 24);
    if (header_width == 0u || header_height == 0u ||
        (uint64_t)header_width * header_height > MAX_TGX_PIXELS) {
        free(source);
        return 1;
    }

    const size_t rgba_size = (size_t)header_width * header_height * RGBA_BYTES;
    rgba = (uint8_t *)malloc(rgba_size);
    if (rgba == NULL || !stronghold_tgx_decode_file(
            source, (size_t)length, NULL, 0, &width, &height, rgba, rgba_size) ||
        width != header_width || height != header_height) {
        free(rgba);
        free(source);
        return 1;
    }

    output = fopen(argv[2], "wb");
    if (output == NULL || fwrite(rgba, 1, rgba_size, output) != rgba_size) {
        if (output != NULL)
            fclose(output);
        free(rgba);
        free(source);
        return 1;
    }
    fclose(output);
    printf("C_TGX_DECODE_PASS width=%u height=%u rgba_bytes=%zu\n",
           width, height, rgba_size);
    free(rgba);
    free(source);
    return 0;
}
