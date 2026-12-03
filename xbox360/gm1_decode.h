#ifndef STRONGHOLD_GM1_DECODE_H
#define STRONGHOLD_GM1_DECODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t width;
    uint32_t height;
    size_t rgba_bytes;
    uint8_t *rgba;
} StrongholdGm1Image;

// Decodes one non-tile GM1 entry into tightly packed RGBA8.
// Supported image types: TGX interface/font/constant-size, palette animation,
// and uncompressed RGB555 miscellaneous images. Tile collections need a
// separate atlas/tileset pass and are intentionally rejected here.
bool stronghold_gm1_decode_image(
    const uint8_t *file_data,
    size_t file_size,
    uint32_t image_index,
    StrongholdGm1Image *image);

void stronghold_gm1_image_free(StrongholdGm1Image *image);

#endif
