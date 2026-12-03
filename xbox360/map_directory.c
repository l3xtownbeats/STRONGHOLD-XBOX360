#include "map_directory.h"

#include <string.h>

static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static bool range_fits(size_t total, size_t offset, size_t length)
{
    return offset <= total && length <= total - offset;
}

bool stronghold_map_directory_parse(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    StrongholdMapDirectory *directory)
{
    if (directory == NULL)
        return false;
    memset(directory, 0, sizeof(*directory));

    if (file_data == NULL ||
        !range_fits(file_size, directory_offset, 12u))
        return false;

    const uint8_t *p = file_data + directory_offset;
    const uint32_t directory_size = read_u32_le(p);
    const uint32_t data_size = read_u32_le(p + 4u);
    const uint32_t section_count = read_u32_le(p + 8u);

    uint32_t slots;
    if (directory_size == 2036u)
        slots = 100u;
    else if (directory_size == 3036u)
        slots = 150u;
    else
        return false;

    if (section_count == 0u || section_count > slots)
        return false;

    const size_t expected_directory_size = 36u + (size_t)slots * 20u;
    if (directory_size != expected_directory_size ||
        !range_fits(file_size, directory_offset, directory_size))
        return false;

    const size_t data_offset = directory_offset + directory_size;
    if (!range_fits(file_size, data_offset, data_size))
        return false;

    size_t cursor = directory_offset + 12u;
    for (size_t i = 0; i < 5u; ++i, cursor += 4u)
        directory->metadata[i] = read_u32_le(file_data + cursor);

    const size_t arrays = cursor;
    const size_t uncompressed_array = arrays;
    const size_t stored_array = arrays + (size_t)slots * 4u;
    const size_t id_array = stored_array + (size_t)slots * 4u;
    const size_t compression_array = id_array + (size_t)slots * 4u;
    const size_t offset_array = compression_array + (size_t)slots * 4u;
    const size_t trailing = offset_array + (size_t)slots * 4u;

    directory->directory_size = directory_size;
    directory->data_size = data_size;
    directory->section_count = section_count;
    directory->slot_count = slots;
    directory->trailing_metadata = read_u32_le(file_data + trailing);

    for (uint32_t i = 0; i < section_count; ++i) {
        StrongholdMapSectionInfo *section = &directory->sections[i];
        section->uncompressed_size = read_u32_le(file_data + uncompressed_array + (size_t)i * 4u);
        section->stored_size = read_u32_le(file_data + stored_array + (size_t)i * 4u);
        section->id = read_u32_le(file_data + id_array + (size_t)i * 4u);
        section->compression = read_u32_le(file_data + compression_array + (size_t)i * 4u);
        section->offset = read_u32_le(file_data + offset_array + (size_t)i * 4u);

        if (section->id == 0u ||
            section->uncompressed_size == 0u ||
            section->stored_size == 0u ||
            section->compression > 1u ||
            (section->compression == 0u &&
             section->uncompressed_size != section->stored_size) ||
            section->offset > data_size ||
            section->stored_size > data_size - section->offset) {
            memset(directory, 0, sizeof(*directory));
            return false;
        }

        for (uint32_t j = 0; j < i; ++j) {
            if (directory->sections[j].id == section->id) {
                memset(directory, 0, sizeof(*directory));
                return false;
            }
        }
    }

    return true;
}

bool stronghold_map_directory_get_section(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint32_t section_id,
    const uint8_t **section_data,
    size_t *section_size)
{
    if (section_data != NULL)
        *section_data = NULL;
    if (section_size != NULL)
        *section_size = 0u;

    if (file_data == NULL || directory == NULL ||
        section_data == NULL || section_size == NULL ||
        directory->section_count == 0u ||
        directory->directory_size == 0u)
        return false;

    const size_t data_offset = directory_offset + directory->directory_size;
    if (!range_fits(file_size, data_offset, directory->data_size))
        return false;

    for (uint32_t i = 0; i < directory->section_count; ++i) {
        const StrongholdMapSectionInfo *section = &directory->sections[i];
        if (section->id != section_id)
            continue;
        if (section->offset > directory->data_size ||
            section->stored_size > directory->data_size - section->offset)
            return false;
        *section_data = file_data + data_offset + section->offset;
        *section_size = section->stored_size;
        return true;
    }
    return false;
}
