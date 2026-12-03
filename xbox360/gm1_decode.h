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

enum {
    STRONGHOLD_GM1_TILE_WIDTH = 30,
    STRONGHOLD_GM1_TILE_HEIGHT = 16,
    STRONGHOLD_GM1_TILE_RGBA_BYTES = STRONGHOLD_GM1_TILE_WIDTH *
                                    STRONGHOLD_GM1_TILE_HEIGHT * 4
};

typedef struct {
    uint32_t tile_count;
    size_t rgba_bytes;
    uint8_t *rgba;
} StrongholdGm1Tileset;

// Decodes the 30x16 RGB555 diamond tiles stored at the start of each TYPE_TILE
// GM1 entry. Building/decoration TGX pieces are separate and are not included.
bool stronghold_gm1_decode_tiles(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGm1Tileset *tileset);

void stronghold_gm1_tileset_free(StrongholdGm1Tileset *tileset);

#endif
