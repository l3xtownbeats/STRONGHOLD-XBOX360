#include "gm1_decode.h"

#include <stdlib.h>
#include <string.h>

#include "tgx_decode.h"

enum {
    GM1_FIXED_HEADER_BYTES = 88,
    GM1_PALETTE_ENTRIES = 10 * 256,
    GM1_PALETTE_BYTES = GM1_PALETTE_ENTRIES * 2,
    GM1_IMAGE_HEADER_BYTES = 16,
    GM1_MAX_IMAGES = 2048,
    GM1_MAX_PIXELS = 8 * 1024 * 1024,
    GM1_TYPE_INTERFACE = 1,
    GM1_TYPE_ANIMATION = 2,
    GM1_TYPE_TILE = 3,
    GM1_TYPE_FONT = 4,
    GM1_TYPE_MISC1 = 5,
    GM1_TYPE_CONSTSIZE = 6,
    GM1_TYPE_MISC2 = 7
};

typedef struct {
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
} Gm1ImageHeader;

static uint16_t u16_le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static bool range_fits(size_t total, size_t offset, size_t count)
{
    return offset <= total && count <= total - offset;
}

static bool parse_image_header(
    const uint8_t *file_data,
    size_t file_size,
    size_t header_offset,
    Gm1ImageHeader *header)
{
    if (!range_fits(file_size, header_offset, GM1_IMAGE_HEADER_BYTES))
        return false;

    const uint8_t *p = file_data + header_offset;
    header->width = u16_le(p + 0);
    header->height = u16_le(p + 2);
    header->offset_x = u16_le(p + 4);
    header->offset_y = u16_le(p + 6);
    header->part = p[8];
    header->parts = p[9];
    header->tile_offset_y = u16_le(p + 10);
    header->direction = p[12];
    header->horizontal_offset = p[13];
    header->part_width = p[14];
    header->color = p[15];

    return header->width != 0 && header->height != 0;
}

static bool decode_555(
    const uint8_t *input,
    size_t input_size,
    uint32_t width,
    uint32_t height,
    uint8_t *rgba,
    size_t rgba_bytes)
{
    const uint64_t pixel_count_64 = (uint64_t)width * (uint64_t)height;
    if (pixel_count_64 > SIZE_MAX / 2u || pixel_count_64 > SIZE_MAX / 4u)
        return false;

    const size_t pixel_count = (size_t)pixel_count_64;
    const size_t required_input = pixel_count * 2u;
    if (input_size < required_input || rgba_bytes < pixel_count * 4u)
        return false;

    for (size_t i = 0; i < pixel_count; ++i) {
        const uint16_t pixel = u16_le(input + i * 2u);
        rgba[i * 4u + 0] = (uint8_t)(((pixel >> 10) & 0x1Fu) << 3);
        rgba[i * 4u + 1] = (uint8_t)(((pixel >> 5) & 0x1Fu) << 3);
        rgba[i * 4u + 2] = (uint8_t)((pixel & 0x1Fu) << 3);
        rgba[i * 4u + 3] = (pixel & 0x8000u) != 0u ? 0xFFu : 0u;
    }
    return true;
}

bool stronghold_gm1_get_entry_info(
    const uint8_t *file_data,
    size_t file_size,
    uint32_t image_index,
    StrongholdGm1EntryInfo *info)
{
    if (info == NULL)
        return false;
    memset(info, 0, sizeof(*info));
    if (file_data == NULL ||
        file_size < GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES)
        return false;

    const uint32_t image_count = u32_le(file_data + 12);
    const uint32_t data_type = u32_le(file_data + 20);
    if (image_count == 0u || image_count > GM1_MAX_IMAGES ||
        image_index >= image_count ||
        data_type < GM1_TYPE_INTERFACE || data_type > GM1_TYPE_MISC2)
        return false;

    const size_t offsets_offset = GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES;
    if ((size_t)image_count > (SIZE_MAX - offsets_offset) / 24u)
        return false;
    const size_t sizes_offset = offsets_offset + (size_t)image_count * 4u;
    const size_t headers_offset = sizes_offset + (size_t)image_count * 4u;
    const size_t data_offset = headers_offset +
        (size_t)image_count * GM1_IMAGE_HEADER_BYTES;
    if (data_offset > file_size)
        return false;

    const uint32_t entry_offset = u32_le(
        file_data + offsets_offset + (size_t)image_index * 4u);
    const uint32_t entry_size = u32_le(
        file_data + sizes_offset + (size_t)image_index * 4u);
    const size_t data_bytes = file_size - data_offset;
    if ((size_t)entry_offset > data_bytes ||
        (size_t)entry_size > data_bytes - (size_t)entry_offset)
        return false;

    Gm1ImageHeader header;
    if (!parse_image_header(file_data, file_size,
            headers_offset + (size_t)image_index * GM1_IMAGE_HEADER_BYTES,
            &header))
        return false;

    info->data_type = data_type;
    info->entry_count = image_count;
    info->entry_offset = entry_offset;
    info->entry_size = entry_size;
    info->width = header.width;
    info->height = header.height;
    info->offset_x = header.offset_x;
    info->offset_y = header.offset_y;
    info->part = header.part;
    info->parts = header.parts;
    info->tile_offset_y = header.tile_offset_y;
    info->direction = header.direction;
    info->horizontal_offset = header.horizontal_offset;
    info->part_width = header.part_width;
    info->color = header.color;
    return true;
}

bool stronghold_gm1_decode_image(
    const uint8_t *file_data,
    size_t file_size,
    uint32_t image_index,
    StrongholdGm1Image *image)
{
    if (image == NULL)
        return false;
    memset(image, 0, sizeof(*image));

    if (file_data == NULL || file_size < GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES)
        return false;

    // Sourcehold's GM1 header places the entry count at byte 12 and type at byte 20.
    const uint32_t image_count = u32_le(file_data + 12);
    const uint32_t data_type = u32_le(file_data + 20);
    if (image_count == 0 || image_count > GM1_MAX_IMAGES || image_index >= image_count)
        return false;
    if (data_type < GM1_TYPE_INTERFACE || data_type > GM1_TYPE_MISC2 || data_type == GM1_TYPE_TILE)
        return false;

    const size_t palette_offset = GM1_FIXED_HEADER_BYTES;
    const size_t offsets_offset = palette_offset + GM1_PALETTE_BYTES;
    if ((size_t)image_count > (SIZE_MAX - offsets_offset) / 24u)
        return false;

    const size_t sizes_offset = offsets_offset + (size_t)image_count * 4u;
    const size_t image_headers_offset = sizes_offset + (size_t)image_count * 4u;
    const size_t data_offset = image_headers_offset + (size_t)image_count * GM1_IMAGE_HEADER_BYTES;
    if (data_offset > file_size)
        return false;

    uint16_t palette[GM1_PALETTE_ENTRIES];
    for (size_t i = 0; i < GM1_PALETTE_ENTRIES; ++i)
        palette[i] = u16_le(file_data + palette_offset + i * 2u);

    const uint32_t entry_offset = u32_le(file_data + offsets_offset + (size_t)image_index * 4u);
    const uint32_t entry_size = u32_le(file_data + sizes_offset + (size_t)image_index * 4u);
    Gm1ImageHeader header;
    if (!parse_image_header(
            file_data, file_size,
            image_headers_offset + (size_t)image_index * GM1_IMAGE_HEADER_BYTES,
            &header))
        return false;

    const size_t compressed_bytes = file_size - data_offset;
    if ((size_t)entry_offset > compressed_bytes ||
        (size_t)entry_size > compressed_bytes - (size_t)entry_offset)
        return false;

    /*
     * GM1 type 5 (NoCompression) stores seven fewer rows than its header
     * height. The header height includes this fixed padding; types 1-4, 6
     * and 7 use their declared height directly.
     */
    uint32_t decoded_height = header.height;
    if (data_type == GM1_TYPE_MISC1) {
        if (decoded_height <= 7u)
            return false;
        decoded_height -= 7u;
    }

    const uint64_t pixels_64 =
        (uint64_t)header.width * (uint64_t)decoded_height;
    if (pixels_64 == 0 || pixels_64 > GM1_MAX_PIXELS ||
        pixels_64 > SIZE_MAX / 4u ||
        header.width > 8192u || decoded_height > 8192u)
        return false;

    const size_t pixel_count = (size_t)pixels_64;
    const size_t rgba_bytes = pixel_count * 4u;
    uint8_t *rgba = (uint8_t *)malloc(rgba_bytes);
    if (rgba == NULL)
        return false;

    const uint8_t *entry_data = file_data + data_offset + entry_offset;
    bool ok = false;

    switch (data_type) {
    case GM1_TYPE_INTERFACE:
    case GM1_TYPE_FONT:
    case GM1_TYPE_CONSTSIZE:
        ok = stronghold_tgx_decode_rle(
            entry_data, entry_size, header.width, header.height,
            NULL, 0, rgba, rgba_bytes);
        break;

    case GM1_TYPE_ANIMATION:
        ok = stronghold_tgx_decode_rle(
            entry_data, entry_size, header.width, header.height,
            palette, (uint8_t)(header.color % 10u), rgba, rgba_bytes);
        break;

    case GM1_TYPE_MISC1: {
        /*
         * Stronghold GM1 type 5 stores ARGB1555 rows with seven transparent
         * rows omitted from the payload. The image header keeps the full
         * canvas height; the stored height is header.height - 7.
         */
        if (header.height <= 7u) {
            ok = false;
            break;
        }
        const uint32_t stored_height = (uint32_t)header.height - 7u;
        const uint64_t expected_bytes =
            (uint64_t)header.width * (uint64_t)stored_height * 2u;
        if (expected_bytes != (uint64_t)entry_size) {
            ok = false;
            break;
        }
        memset(rgba, 0, rgba_bytes);
        ok = decode_555(
            entry_data, entry_size, header.width, stored_height, rgba, rgba_bytes);
        break;
    }

    case GM1_TYPE_MISC2:
        ok = decode_555(
            entry_data, entry_size, header.width, decoded_height,
            rgba, rgba_bytes);
        break;

    case GM1_TYPE_TILE:
    default:
        ok = false;
        break;
    }

    if (!ok) {
        free(rgba);
        return false;
    }

    image->width = header.width;
    image->height = decoded_height;
    image->rgba_bytes = rgba_bytes;
    image->rgba = rgba;
    return true;
}


bool stronghold_gm1_decode_tiles(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGm1Tileset *tileset)
{
    static const uint8_t line_widths[STRONGHOLD_GM1_TILE_HEIGHT] = {
        2, 6, 10, 14, 18, 22, 26, 30,
        30, 26, 22, 18, 14, 10, 6, 2
    };

    if (tileset == NULL)
        return false;
    memset(tileset, 0, sizeof(*tileset));

    if (file_data == NULL ||
        file_size < GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES)
        return false;

    const uint32_t entry_count = u32_le(file_data + 12);
    const uint32_t data_type = u32_le(file_data + 20);
    if (entry_count == 0 || entry_count > GM1_MAX_IMAGES ||
        data_type != GM1_TYPE_TILE)
        return false;

    const size_t offsets_offset = GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES;
    if ((size_t)entry_count > (SIZE_MAX - offsets_offset) / 24u)
        return false;

    const size_t sizes_offset = offsets_offset + (size_t)entry_count * 4u;
    const size_t headers_offset = sizes_offset + (size_t)entry_count * 4u;
    const size_t data_offset = headers_offset + (size_t)entry_count * GM1_IMAGE_HEADER_BYTES;
    if (data_offset > file_size)
        return false;

    const size_t compressed_bytes = file_size - data_offset;
    const size_t tile_bytes = STRONGHOLD_GM1_TILE_RGBA_BYTES;
    if ((size_t)entry_count > SIZE_MAX / tile_bytes)
        return false;

    const size_t output_bytes = (size_t)entry_count * tile_bytes;
    uint8_t *output = (uint8_t *)calloc(1, output_bytes);
    if (output == NULL)
        return false;

    for (uint32_t tile_index = 0; tile_index < entry_count; ++tile_index) {
        const uint32_t entry_offset =
            u32_le(file_data + offsets_offset + (size_t)tile_index * 4u);
        const uint32_t entry_size =
            u32_le(file_data + sizes_offset + (size_t)tile_index * 4u);

        if (entry_size < 512u ||
            (size_t)entry_offset > compressed_bytes ||
            (size_t)entry_size > compressed_bytes - (size_t)entry_offset) {
            free(output);
            return false;
        }

        const uint8_t *packed = file_data + data_offset + entry_offset;
        uint8_t *tile = output + (size_t)tile_index * tile_bytes;
        size_t cursor = 0;

        for (uint32_t y = 0; y < STRONGHOLD_GM1_TILE_HEIGHT; ++y) {
            const uint32_t row_width = line_widths[y];
            const uint32_t left = (STRONGHOLD_GM1_TILE_WIDTH - row_width) / 2u;

            for (uint32_t x = 0; x < row_width; ++x) {
                if (cursor > 512u - 2u) {
                    free(output);
                    return false;
                }

                const uint16_t pixel = u16_le(packed + cursor);
                cursor += 2u;

                const size_t destination =
                    ((size_t)y * STRONGHOLD_GM1_TILE_WIDTH + left + x) * 4u;
                tile[destination + 0] = (uint8_t)(((pixel >> 10) & 0x1Fu) << 3);
                tile[destination + 1] = (uint8_t)(((pixel >> 5) & 0x1Fu) << 3);
                tile[destination + 2] = (uint8_t)((pixel & 0x1Fu) << 3);
                tile[destination + 3] = 0xFFu;
            }
        }

        if (cursor != 512u) {
            free(output);
            return false;
        }
    }

    tileset->tile_count = entry_count;
    tileset->rgba_bytes = output_bytes;
    tileset->rgba = output;
    return true;
}


bool stronghold_gm1_decode_tile_collections(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdGm1TileCollections *collections)
{
    enum {
        GM1_TILE_PREFIX_BYTES = 512,
        GM1_MAX_COLLECTION_PIXELS = 8 * 1024 * 1024
    };
    if (collections == NULL)
        return false;
    memset(collections, 0, sizeof(*collections));
    if (file_data == NULL ||
        file_size < GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES)
        return false;

    const uint32_t entry_count = u32_le(file_data + 12);
    if (entry_count == 0 || entry_count > GM1_MAX_IMAGES ||
        u32_le(file_data + 20) != GM1_TYPE_TILE)
        return false;

    const size_t offsets_offset = GM1_FIXED_HEADER_BYTES + GM1_PALETTE_BYTES;
    const size_t sizes_offset = offsets_offset + (size_t)entry_count * 4u;
    const size_t headers_offset = sizes_offset + (size_t)entry_count * 4u;
    const size_t data_offset = headers_offset +
        (size_t)entry_count * GM1_IMAGE_HEADER_BYTES;
    if (data_offset > file_size)
        return false;

    uint32_t group_count = 0;
    uint32_t cursor = 0;
    while (cursor < entry_count) {
        StrongholdGm1EntryInfo first;
        if (!stronghold_gm1_get_entry_info(
                file_data, file_size, cursor, &first) ||
            first.part != 0u || first.parts == 0u ||
            first.parts > entry_count - cursor)
            return false;
        ++group_count;
        cursor += first.parts;
    }

    StrongholdGm1TileCollection *items =
        (StrongholdGm1TileCollection *)calloc(group_count, sizeof(*items));
    if (items == NULL)
        return false;

    const size_t data_bytes = file_size - data_offset;
    size_t total_pixels = 0;
    cursor = 0;
    for (uint32_t group = 0; group < group_count; ++group) {
        StrongholdGm1EntryInfo first;
        if (!stronghold_gm1_get_entry_info(
                file_data, file_size, cursor, &first))
            goto fail;

        uint32_t left = UINT32_MAX;
        uint32_t top = UINT32_MAX;
        uint32_t right = 0;
        uint32_t bottom = 0;
        for (uint32_t part = 0; part < first.parts; ++part) {
            StrongholdGm1EntryInfo info;
            if (!stronghold_gm1_get_entry_info(
                    file_data, file_size, cursor + part, &info) ||
                info.part != part || info.entry_size < GM1_TILE_PREFIX_BYTES)
                goto fail;
            /* horizontal_offset is part of the atlas X origin. */
            const uint32_t origin_x =
                (uint32_t)info.offset_x + info.horizontal_offset;
            const uint32_t x2 = origin_x + info.width;
            const uint32_t y2 = (uint32_t)info.offset_y + info.height;
            if (origin_x < left) left = origin_x;
            if (info.offset_y < top) top = info.offset_y;
            if (x2 > right) right = x2;
            if (y2 > bottom) bottom = y2;
        }

        if (right <= left || bottom <= top ||
            right - left > 8192u || bottom - top > 8192u)
            goto fail;
        const uint64_t pixels64 =
            (uint64_t)(right - left) * (uint64_t)(bottom - top);
        if (pixels64 == 0 || pixels64 > GM1_MAX_COLLECTION_PIXELS ||
            pixels64 > SIZE_MAX / 4u ||
            (size_t)pixels64 > GM1_MAX_COLLECTION_PIXELS - total_pixels)
            goto fail;

        StrongholdGm1TileCollection *out = &items[group];
        out->first_entry = cursor;
        out->part_count = first.parts;
        out->width = right - left;
        out->height = bottom - top;
        out->origin_x = left;
        out->origin_y = top;
        out->rgba_bytes = (size_t)pixels64 * 4u;
        out->rgba = (uint8_t *)calloc(1, out->rgba_bytes);
        if (out->rgba == NULL)
            goto fail;
        total_pixels += (size_t)pixels64;

        for (uint32_t part = 0; part < first.parts; ++part) {
            StrongholdGm1EntryInfo info;
            if (!stronghold_gm1_get_entry_info(
                    file_data, file_size, cursor + part, &info))
                goto fail;
            const size_t offset = info.entry_offset;
            const size_t size = info.entry_size;
            if (offset > data_bytes || size > data_bytes - offset)
                goto fail;

            const uint32_t dest_x =
                (uint32_t)info.offset_x + info.horizontal_offset - left;
            const uint32_t dest_y = (uint32_t)info.offset_y - top;
            const uint64_t part_pixels64 =
                (uint64_t)info.width * (uint64_t)info.height;
            if (part_pixels64 == 0 || part_pixels64 > GM1_MAX_COLLECTION_PIXELS ||
                part_pixels64 > SIZE_MAX / 4u ||
                info.width > 8192u || info.height > 8192u)
                goto fail;
            const size_t part_bytes = (size_t)part_pixels64 * 4u;
            uint8_t *part_rgba = (uint8_t *)malloc(part_bytes);
            if (part_rgba == NULL)
                goto fail;
            const bool decoded = stronghold_tgx_decode_rle(
                file_data + data_offset + offset + GM1_TILE_PREFIX_BYTES,
                size - GM1_TILE_PREFIX_BYTES,
                info.width, info.height, NULL, 0, part_rgba, part_bytes);
            if (!decoded) {
                free(part_rgba);
                goto fail;
            }

            // Match Sourcehold's atlas origin (offsetX + horizOffset, offsetY).
            // Clip at collection bounds instead of permitting an out-of-range write.
            for (uint32_t y = 0; y < info.height; ++y) {
                const uint32_t dy = dest_y + y;
                if (dy >= out->height) continue;
                for (uint32_t x = 0; x < info.width; ++x) {
                    const uint32_t dx = dest_x + x;
                    if (dx >= out->width) continue;
                    const size_t si =
                        ((size_t)y * info.width + x) * 4u;
                    if (part_rgba[si + 3u] == 0u) continue;
                    const size_t di =
                        ((size_t)dy * out->width + dx) * 4u;
                    memcpy(out->rgba + di, part_rgba + si, 4u);
                }
            }
            free(part_rgba);
        }
        cursor += first.parts;
    }

    collections->collection_count = group_count;
    collections->items = items;
    return true;

fail:
    for (uint32_t i = 0; i < group_count; ++i)
        free(items[i].rgba);
    free(items);
    return false;
}

void stronghold_gm1_tile_collections_free(
    StrongholdGm1TileCollections *collections)
{
    if (collections == NULL)
        return;
    if (collections->items != NULL) {
        for (uint32_t i = 0; i < collections->collection_count; ++i)
            free(collections->items[i].rgba);
        free(collections->items);
    }
    memset(collections, 0, sizeof(*collections));
}


void stronghold_gm1_tileset_free(StrongholdGm1Tileset *tileset)
{
    if (tileset == NULL)
        return;
    free(tileset->rgba);
    memset(tileset, 0, sizeof(*tileset));
}

void stronghold_gm1_image_free(StrongholdGm1Image *image)
{
    if (image == NULL)
        return;
    free(image->rgba);
    memset(image, 0, sizeof(*image));
}
