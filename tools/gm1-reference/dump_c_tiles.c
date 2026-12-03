#include "gm1_decode.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    FILE *input;
    FILE *output;
    long length;
    uint8_t *bytes;
    StrongholdGm1Tileset tileset = { 0 };
    if (argc != 3) return 2;
    input = fopen(argv[1], "rb");
    if (input == NULL || fseek(input, 0, SEEK_END) != 0) return 1;
    length = ftell(input);
    if (length <= 0 || fseek(input, 0, SEEK_SET) != 0) return 1;
    bytes = (uint8_t *)malloc((size_t)length);
    if (bytes == NULL || fread(bytes, 1, (size_t)length, input) != (size_t)length) return 1;
    fclose(input);
    if (!stronghold_gm1_decode_tiles(bytes, (size_t)length, &tileset)) return 1;
    output = fopen(argv[2], "wb");
    if (output == NULL || fwrite(tileset.rgba, 1, tileset.rgba_bytes, output) != tileset.rgba_bytes) return 1;
    fclose(output);
    printf("C_DECODER_EXPORT_PASS records=%u rgba_bytes=%zu\n", tileset.tile_count, tileset.rgba_bytes);
    stronghold_gm1_tileset_free(&tileset);
    free(bytes);
    return 0;
}
