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

/*
 * Parse a directory at a caller-identified file offset. The directory
 * describes the section-data region immediately following the directory.
 * All lengths, flags, counts and section ranges are validated before success.
 */
bool stronghold_map_directory_parse(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    StrongholdMapDirectory *directory);

/* Return a checked pointer/length for a section's stored bytes. */
bool stronghold_map_directory_get_section(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint32_t section_id,
    const uint8_t **section_data,
    size_t *section_size);

#endif
