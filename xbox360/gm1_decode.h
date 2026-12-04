#ifndef STRONGHOLD_GM1_DECODE_H
#define STRONGHOLD_GM1_DECODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t data_type;
    uint32_t entry_count;
    uint32_t entry_offset;
    uint32_t entry_size;
    uint16_t width;
    uint16_t height;
    uint16_t offset_x;
    uint16_t offset_y;
    uint8_t part;
    uint8_t parts;
    uint16_t tile_offset_y;
    uint8_t direction;
    uint8_t horizontal_offset;
    uint8_t part_width;
    uint8_t color;
} StrongholdGm1EntryInfo;

// Returns validated per-entry table/header metadata without interpreting the
// TYPE_TILE payload tail. All offsets are relative to the GM1 data block.
bool stronghold_gm1_get_entry_info(
    const uint8_t *file_data,
    size_t file_size,
    uint32_t image_index,
    StrongholdGm1EntryInfo *info);

typedef struct {
    uint32_t width;
    /* Decoded pixel height; may be seven rows shorter than declared_height. */
    uint32_t height;
    /* Original GM1 image-header height, preserved for placement/layout. */
    uint32_t declared_height;
    size_t rgba_bytes;
    uint8_t *rgba;
} StrongholdGm1Image;

// Decodes one non-tile GM1 entry into tightly packed RGBA8.
// Supported image types: TGX interface/font/constant-size, palette animation,
// and uncompressed RGB555 miscellaneous images. For TYPE_MISC1 only, an
// exact width*(header_height-7)*2 payload is decoded at its stored pixel
// height; declared_height preserves the GM1 header value. Tile collections
// need a separate atlas/tileset pass and are intentionally rejected here.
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


typedef struct {
    uint32_t first_entry;
    uint32_t part_count;
    uint32_t width;
    uint32_t height;
    size_t rgba_bytes;
    uint8_t *rgba;
} StrongholdGm1TileCollection;

typedef struct {
    uint32_t collection_count;
    StrongholdGm1TileCollection *items;
} StrongholdGm1TileCollections;

// Reconstructs TYPE_TILE building/decoration TGX parts into one RGBA atlas
// per collection. Collection groups must partition the entry table in order.
bool stronghold_gm1_decode_tile_collections(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGm1TileCollections *collections);

void stronghold_gm1_tile_collections_free(
    StrongholdGm1TileCollections *collections);

void stronghold_gm1_tileset_free(StrongholdGm1Tileset *tileset);

#endif
