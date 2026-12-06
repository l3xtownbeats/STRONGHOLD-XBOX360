#include "map_decode.h"

#include <stdlib.h>
#include <string.h>

#include "third_party/zlib_blast/blast.h"

enum {
    MAP_FILE_PREFIX_BYTES = 8,
    MAP_SECTION_HEADER_BYTES = 12,
    MAP_PALETTE_BYTES = 512,
    MAP_MAX_COMPRESSED_BYTES = 32 * 1024,
    MAP_MAX_UNCOMPRESSED_BYTES = 8 * 1024 * 1024,
    MAP_MAX_PREVIEW_PIXELS = 2 * 1024 * 1024
};

typedef struct {
    const uint8_t *data;
    size_t size;
    bool supplied;
} MapBlastInput;

typedef struct {
    uint8_t *data;
    size_t capacity;
    size_t written;
} MapBlastOutput;

static uint16_t read_u16_le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint32_t crc32_ieee(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static unsigned map_blast_input(void *opaque, unsigned char **buffer)
{
    MapBlastInput *input = (MapBlastInput *)opaque;
    if (input->supplied)
        return 0;

    input->supplied = true;
    *buffer = (unsigned char *)(uintptr_t)input->data;
    return (unsigned)input->size;
}

static int map_blast_output(void *opaque, unsigned char *buffer, unsigned length)
{
    MapBlastOutput *output = (MapBlastOutput *)opaque;
    if ((size_t)length > output->capacity - output->written)
        return 1;

    memcpy(output->data + output->written, buffer, length);
    output->written += length;
    return 0;
}

static uint32_t integer_sqrt(uint32_t value)
{
    uint32_t low = 0;
    uint32_t high = 46341u;
    while (low + 1u < high) {
        const uint32_t middle = low + (high - low) / 2u;
        if ((uint64_t)middle * middle <= value)
            low = middle;
        else
            high = middle;
    }
    return low;
}

void stronghold_map_rgb555_to_rgba(uint16_t pixel, uint8_t rgba[4])
{
    if (rgba == NULL)
        return;

    /* Match Sourcehold's serial palette expansion (5-bit replication),
     * not a lossy left shift that caps full intensity at 248. */
    const uint8_t red5 = (uint8_t)((pixel >> 10) & 0x1Fu);
    const uint8_t green5 = (uint8_t)((pixel >> 5) & 0x1Fu);
    const uint8_t blue5 = (uint8_t)(pixel & 0x1Fu);
    rgba[0] = (uint8_t)((red5 << 3) | (red5 >> 2));
    rgba[1] = (uint8_t)((green5 << 3) | (green5 >> 2));
    rgba[2] = (uint8_t)((blue5 << 3) | (blue5 >> 2));
    rgba[3] = 0xFFu;
}

bool stronghold_map_decode_preview(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdMapPreview *preview)
{
    if (preview == NULL)
        return false;
    memset(preview, 0, sizeof(*preview));

    if (file_data == NULL ||
        file_size < MAP_FILE_PREFIX_BYTES + MAP_SECTION_HEADER_BYTES)
        return false;

    if (read_u32_le(file_data) != 0xFFFFFFFFu)
        return false;

    // The second DWORD in the original MAP header is undocumented and preserved.
    const size_t section_header_offset = MAP_FILE_PREFIX_BYTES;
    const uint32_t uncompressed_size = read_u32_le(file_data + section_header_offset);
    const uint32_t compressed_size = read_u32_le(file_data + section_header_offset + 4);
    const uint32_t expected_crc = read_u32_le(file_data + section_header_offset + 8);
    const size_t compressed_offset = section_header_offset + MAP_SECTION_HEADER_BYTES;

    if (compressed_size == 0 ||
        compressed_size > MAP_MAX_COMPRESSED_BYTES ||
        uncompressed_size < MAP_PALETTE_BYTES + 1u ||
        uncompressed_size > MAP_MAX_UNCOMPRESSED_BYTES ||
        compressed_offset > file_size ||
        compressed_size > file_size - compressed_offset)
        return false;

    uint8_t *uncompressed = (uint8_t *)malloc(uncompressed_size);
    if (uncompressed == NULL)
        return false;

    MapBlastInput input = {
        .data = file_data + compressed_offset,
        .size = compressed_size,
        .supplied = false
    };
    MapBlastOutput output = {
        .data = uncompressed,
        .capacity = uncompressed_size,
        .written = 0
    };

    // blast() keeps a 4 KiB sliding window internally and emits bounded chunks.
    // The source is intentionally consumed from memory; no unbounded callbacks
    // or filesystem reads occur inside the decompressor.
    const int blast_status = blast(
        map_blast_input, &input,
        map_blast_output, &output,
        NULL, NULL);

    if (blast_status != 0 || output.written != uncompressed_size) {
        free(uncompressed);
        return false;
    }

    const size_t pixel_bytes = (size_t)uncompressed_size - MAP_PALETTE_BYTES;
    if (pixel_bytes > MAP_MAX_PREVIEW_PIXELS) {
        free(uncompressed);
        return false;
    }

    const uint32_t dimension = integer_sqrt((uint32_t)pixel_bytes);
    if (dimension == 0 ||
        (uint64_t)dimension * dimension != pixel_bytes ||
        (size_t)dimension > SIZE_MAX / (size_t)dimension ||
        pixel_bytes > SIZE_MAX / 4u) {
        free(uncompressed);
        return false;
    }

    const size_t rgba_bytes = pixel_bytes * 4u;
    uint8_t *rgba = (uint8_t *)malloc(rgba_bytes);
    if (rgba == NULL) {
        free(uncompressed);
        return false;
    }

    uint16_t palette[256];
    for (size_t i = 0; i < 256; ++i)
        palette[i] = read_u16_le(uncompressed + i * 2u);

    const uint8_t *indices = uncompressed + MAP_PALETTE_BYTES;
    for (size_t i = 0; i < pixel_bytes; ++i)
        stronghold_map_rgb555_to_rgba(palette[indices[i]], rgba + i * 4u);

    const uint32_t actual_crc = crc32_ieee(uncompressed, uncompressed_size);

    preview->width = dimension;
    preview->height = dimension;
    preview->rgba_bytes = rgba_bytes;
    preview->rgba = rgba;
    preview->compressed_bytes = compressed_size;
    preview->uncompressed_bytes = uncompressed_size;
    preview->expected_crc32 = expected_crc;
    preview->actual_crc32 = actual_crc;
    preview->crc_matches = expected_crc == actual_crc;

    free(uncompressed);
    return true;
}

void stronghold_map_preview_free(StrongholdMapPreview *preview)
{
    if (preview == NULL)
        return;
    free(preview->rgba);
    memset(preview, 0, sizeof(*preview));
}
