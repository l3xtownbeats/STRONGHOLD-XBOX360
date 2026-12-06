#include "map_directory.h"

#include <limits.h>
#include <string.h>

#include "third_party/zlib_blast/blast.h"

enum {
    MAP_MAGIC = 0xFFFFFFFFu,
    MAP_PREVIEW_HEADER_BYTES = 12u,
    MAP_DESCRIPTION_HEADER_BYTES = 24u,
    MAP_DIRECTORY_HEADER_BYTES = 12u,
    MAP_DIRECTORY_FIXED_BYTES = 36u,
    MAP_SECTION_HEADER_BYTES = 12u,
    MAP_MAX_DESCRIPTION_BYTES = 8u * 1024u * 1024u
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

static uint32_t crc32_ieee(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8u; ++bit) {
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
        return 0u;

    input->supplied = true;
    *buffer = (unsigned char *)(uintptr_t)input->data;
    return (unsigned)input->size;
}

static int map_blast_output(void *opaque, unsigned char *buffer, unsigned length)
{
    MapBlastOutput *output = (MapBlastOutput *)opaque;
    if (output->written > output->capacity ||
        (size_t)length > output->capacity - output->written)
        return 1;

    memcpy(output->data + output->written, buffer, length);
    output->written += length;
    return 0;
}

static bool skip_sized_block(
    const uint8_t *file_data,
    size_t file_size,
    size_t *cursor,
    uint32_t minimum_payload,
    uint32_t *payload_size)
{
    if (!range_fits(file_size, *cursor, 4u))
        return false;

    const uint32_t length = read_u32_le(file_data + *cursor);
    *cursor += 4u;
    if (length < minimum_payload || !range_fits(file_size, *cursor, length))
        return false;

    if (payload_size != NULL)
        *payload_size = length;
    *cursor += length;
    return true;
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
        !range_fits(file_size, directory_offset, MAP_DIRECTORY_HEADER_BYTES))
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

    const size_t expected_directory_size =
        MAP_DIRECTORY_FIXED_BYTES + (size_t)slots * 20u;
    if (directory_size != expected_directory_size ||
        !range_fits(file_size, directory_offset, directory_size))
        return false;

    const size_t data_offset = directory_offset + directory_size;
    if (!range_fits(file_size, data_offset, data_size))
        return false;

    size_t cursor = directory_offset + MAP_DIRECTORY_HEADER_BYTES;
    for (size_t i = 0; i < 5u; ++i, cursor += 4u)
        directory->metadata[i] = read_u32_le(file_data + cursor);

    const size_t arrays = cursor;
    const size_t uncompressed_array = arrays;
    const size_t stored_array = uncompressed_array + (size_t)slots * 4u;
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
        section->uncompressed_size =
            read_u32_le(file_data + uncompressed_array + (size_t)i * 4u);
        section->stored_size =
            read_u32_le(file_data + stored_array + (size_t)i * 4u);
        section->id = read_u32_le(file_data + id_array + (size_t)i * 4u);
        section->compression =
            read_u32_le(file_data + compression_array + (size_t)i * 4u);
        section->offset =
            read_u32_le(file_data + offset_array + (size_t)i * 4u);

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
            const StrongholdMapSectionInfo *previous = &directory->sections[j];
            const bool duplicate_id = previous->id == section->id;
            const bool overlaps =
                section->offset < previous->offset + previous->stored_size &&
                previous->offset < section->offset + section->stored_size;
            if (duplicate_id || overlaps) {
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
        directory->section_count > STRONGHOLD_MAP_MAX_SECTIONS ||
        directory->directory_size == 0u ||
        !range_fits(file_size, directory_offset, directory->directory_size))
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

bool stronghold_map_directory_decode_section(
    const uint8_t *file_data,
    size_t file_size,
    size_t directory_offset,
    const StrongholdMapDirectory *directory,
    uint32_t section_id,
    uint8_t *output,
    size_t output_capacity,
    size_t *output_size,
    bool *crc_matches)
{
    if (output_size != NULL)
        *output_size = 0u;
    if (crc_matches != NULL)
        *crc_matches = false;

    if (output == NULL || output_size == NULL)
        return false;

    const uint8_t *stored = NULL;
    size_t stored_size = 0u;
    if (!stronghold_map_directory_get_section(
            file_data, file_size, directory_offset, directory,
            section_id, &stored, &stored_size))
        return false;

    const StrongholdMapSectionInfo *entry = NULL;
    for (uint32_t i = 0; i < directory->section_count; ++i) {
        if (directory->sections[i].id == section_id) {
            entry = &directory->sections[i];
            break;
        }
    }
    if (entry == NULL || entry->uncompressed_size > output_capacity)
        return false;

    if (entry->compression == 0u) {
        if (stored_size != entry->uncompressed_size)
            return false;
        memcpy(output, stored, stored_size);
        *output_size = stored_size;
        if (crc_matches != NULL)
            *crc_matches = true; /* No CRC is stored for raw directory sections. */
        return true;
    }

    if (stored_size < MAP_SECTION_HEADER_BYTES)
        return false;

    const uint32_t inner_uncompressed = read_u32_le(stored);
    const uint32_t inner_compressed = read_u32_le(stored + 4u);
    const uint32_t expected_crc = read_u32_le(stored + 8u);
    if (inner_uncompressed != entry->uncompressed_size ||
        inner_compressed != stored_size - MAP_SECTION_HEADER_BYTES ||
        inner_compressed == 0u)
        return false;

    MapBlastInput input = {
        .data = stored + MAP_SECTION_HEADER_BYTES,
        .size = inner_compressed,
        .supplied = false
    };
    MapBlastOutput decoded = {
        .data = output,
        .capacity = output_capacity,
        .written = 0u
    };

    const int blast_status = blast(
        map_blast_input, &input,
        map_blast_output, &decoded,
        NULL, NULL);

    if (blast_status != 0 || decoded.written != entry->uncompressed_size)
        return false;

    const bool crc_ok =
        crc32_ieee(output, decoded.written) == expected_crc;
    if (crc_matches != NULL)
        *crc_matches = crc_ok;
    if (!crc_ok)
        return false;

    *output_size = decoded.written;
    return true;
}

bool stronghold_map_container_parse(
    const uint8_t *file_data,
    size_t file_size,
    StrongholdMapContainer *container)
{
    if (container == NULL)
        return false;
    memset(container, 0, sizeof(*container));

    if (file_data == NULL || !range_fits(file_size, 0u, 20u) ||
        read_u32_le(file_data) != MAP_MAGIC)
        return false;

    const uint32_t preview_size = read_u32_le(file_data + 4u);
    const uint32_t preview_uncompressed = read_u32_le(file_data + 8u);
    const uint32_t preview_compressed = read_u32_le(file_data + 12u);
    const uint32_t preview_crc = read_u32_le(file_data + 16u);

    if (preview_size < MAP_PREVIEW_HEADER_BYTES ||
        preview_compressed == 0u ||
        preview_size - MAP_PREVIEW_HEADER_BYTES != preview_compressed ||
        !range_fits(file_size, 8u, preview_size))
        return false;

    size_t cursor = 8u + preview_size;
    if (!range_fits(file_size, cursor, MAP_DESCRIPTION_HEADER_BYTES))
        return false;

    const uint32_t description_size = read_u32_le(file_data + cursor);
    const uint32_t description_uncompressed = read_u32_le(file_data + cursor + 12u);
    const uint32_t description_compressed = read_u32_le(file_data + cursor + 16u);
    const uint32_t description_crc = read_u32_le(file_data + cursor + 20u);

    if (description_compressed == 0u ||
        description_compressed > UINT32_MAX - 20u ||
        description_size != 20u + description_compressed ||
        description_uncompressed == 0u ||
        description_uncompressed > MAP_MAX_DESCRIPTION_BYTES)
        return false;

    const size_t description_total =
        MAP_DESCRIPTION_HEADER_BYTES + (size_t)description_compressed;
    if (!range_fits(file_size, cursor, description_total))
        return false;
    cursor += description_total;

    if (!skip_sized_block(file_data, file_size, &cursor, 8u,
                          &container->u_block_sizes[0]) ||
        !skip_sized_block(file_data, file_size, &cursor, 28u,
                          &container->u_block_sizes[1]) ||
        !skip_sized_block(file_data, file_size, &cursor, 12u,
                          &container->u_block_sizes[2]))
        return false;

    /*
     * Retail MAP variants exist with either a 12-byte U4 payload followed
     * by a reserved DWORD, or an empty U4 block followed immediately by the
     * directory. Detect the directory by its validated size signature rather
     * than consuming the first DWORD unconditionally as reserved metadata.
     */
    if (!range_fits(file_size, cursor, 4u))
        return false;
    const uint32_t u4_size = read_u32_le(file_data + cursor);
    if (u4_size == 0u) {
        container->u_block_sizes[3] = 0u;
        cursor += 4u;
    } else if (u4_size == 4u || u4_size == 8u || u4_size == 12u) {
        /*
         * Original Stronghold MAPs contain compact 4-byte and 8-byte U4
         * payloads as well as the full 12-byte form. The following reserved
         * DWORD is still checked separately.
         */
        if (!skip_sized_block(file_data, file_size, &cursor, u4_size,
                              &container->u_block_sizes[3]) ||
            !range_fits(file_size, cursor, 4u))
            return false;
    } else {
        return false;
    }

    size_t directory_offset = cursor;
    uint32_t directory_signature = read_u32_le(file_data + directory_offset);
    if (directory_signature != 2036u && directory_signature != 3036u) {
        if (!range_fits(file_size, cursor, 8u))
            return false;
        container->reserved = read_u32_le(file_data + cursor);
        cursor += 4u;
        directory_offset = cursor;
    }

    if (!stronghold_map_directory_parse(
            file_data, file_size, directory_offset, &container->directory)) {
        memset(container, 0, sizeof(*container));
        return false;
    }
    cursor = directory_offset;

    container->preview_uncompressed_size = preview_uncompressed;
    container->preview_compressed_size = preview_compressed;
    container->preview_crc32 = preview_crc;
    container->description_uncompressed_size = description_uncompressed;
    container->description_compressed_size = description_compressed;
    container->description_crc32 = description_crc;
    container->directory_offset = cursor;
    return true;
}


bool stronghold_map_container_decode_preview(
    const uint8_t *file_data,
    size_t file_size,
    const StrongholdMapContainer *container,
    uint8_t *output,
    size_t output_capacity,
    size_t *output_size,
    bool *crc_matches)
{
    if (output_size != NULL)
        *output_size = 0u;
    if (crc_matches != NULL)
        *crc_matches = false;
    if (file_data == NULL || container == NULL || output == NULL ||
        output_size == NULL || container->preview_uncompressed_size == 0u ||
        container->preview_uncompressed_size > output_capacity ||
        container->preview_compressed_size == 0u ||
        !range_fits(file_size, 20u, container->preview_compressed_size))
        return false;

    MapBlastInput input = {
        .data = file_data + 20u,
        .size = container->preview_compressed_size,
        .supplied = false
    };
    MapBlastOutput decoded = {
        .data = output,
        .capacity = output_capacity,
        .written = 0u
    };
    const int blast_status = blast(
        map_blast_input, &input,
        map_blast_output, &decoded,
        NULL, NULL);
    if (blast_status != 0 ||
        decoded.written != container->preview_uncompressed_size)
        return false;

    const bool crc_ok =
        crc32_ieee(output, decoded.written) == container->preview_crc32;
    if (crc_matches != NULL)
        *crc_matches = crc_ok;
    if (!crc_ok)
        return false;

    *output_size = decoded.written;
    return true;
}
