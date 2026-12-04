#ifndef STRONGHOLD_MAP_DIRECTORY_H
#define STRONGHOLD_MAP_DIRECTORY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { STRONGHOLD_MAP_MAX_SECTIONS = 150 };

typedef struct {
    uint32_t id;
    uint32_t uncompressed_size;
    uint32_t stored_size;
    uint32_t compression;
    uint32_t offset;
} StrongholdMapSectionInfo;

typedef struct {
    uint32_t directory_size;
    uint32_t data_size;
    uint32_t section_count;
    uint32_t slot_count;
    uint32_t metadata[5];
    uint32_t trailing_metadata;
    StrongholdMapSectionInfo sections[STRONGHOLD_MAP_MAX_SECTIONS];
} StrongholdMapDirectory;

typedef struct {
    uint32_t preview_uncompressed_size;
    uint32_t preview_compressed_size;
    uint32_t preview_crc32;
    uint32_t description_uncompressed_size;
    uint32_t description_compressed_size;
    uint32_t description_crc32;
    uint32_t u_block_sizes[4];
    uint32_t reserved;
    size_t directory_offset;
    StrongholdMapDirectory directory;
} StrongholdMapContainer;

/*
 * Parse a directory at a caller-identified file offset. The directory
 * describes the section-data region immediately following the directory.
 * All lengths, flags, counts, duplicate IDs, overlaps and ranges are checked.
 */
bool stronghold_map_directory_parse(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    StrongholdMapDirectory *directory);

/*
 * Decode and validate MAP section 1050. Its four-byte little-endian value is
 * the actual active map side: 160, 200, 300 or 400.
 */
bool stronghold_map_directory_get_map_size(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint16_t *map_size);

/* Return a checked pointer/length for a section's stored bytes. */
bool stronghold_map_directory_get_section(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint32_t section_id,
    const uint8_t **section_data,
    size_t *section_size);

/*
 * Decode an uncompressed section or a PKWARE-DCL section whose stored block
 * contains the standard 12-byte {uncompressed size, compressed size, CRC32}
 * header. The caller owns output memory. CRC mismatches are rejected.
 */
bool stronghold_map_directory_decode_section(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint32_t section_id,
    uint8_t *output,
    size_t output_capacity,
    size_t *output_size,
    bool *crc_matches);

/*
 * Walk the MAP container from its magic/preview through description, U1-U4,
 * reserved DWORD and the section directory. This is structural parsing only:
 * preview/description payloads are not decompressed here.
 */
bool stronghold_map_container_parse(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdMapContainer *container);

#endif
