#ifndef STRONGHOLD_MAP_DECODE_H
#define STRONGHOLD_MAP_DECODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t width;
    uint32_t height;
    size_t rgba_bytes;
    uint8_t *rgba;
    uint32_t compressed_bytes;
    uint32_t uncompressed_bytes;
    uint32_t expected_crc32;
    uint32_t actual_crc32;
    bool crc_matches;
} StrongholdMapPreview;

// Reads and validates the first PKWARE-DCL map section, then converts its
// 256-colour RGB555 preview palette and indexed square into RGBA8.
// A CRC mismatch is reported but does not discard an otherwise valid map,
// matching Sourcehold's warning-only behavior.
bool stronghold_map_decode_preview(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdMapPreview *preview);

void stronghold_map_preview_free(StrongholdMapPreview *preview);

/* Exact Sourcehold RGB555 palette expansion used by MAP preview decoding. */
void stronghold_map_rgb555_to_rgba(uint16_t pixel, uint8_t rgba[4]);

#endif
