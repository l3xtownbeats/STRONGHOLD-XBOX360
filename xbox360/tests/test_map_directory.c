#include "map_directory.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    TEST_SECTION_ID = 1005,
    TEST_DATA_BYTES = 4,
    TEST_PREVIEW_BYTES = 13
};

static void write_u32_le(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static size_t directory_size_for_slots(uint32_t slots)
{
    return 36u + (size_t)slots * 20u;
}

static size_t write_directory(
    uint8_t *buffer,
    size_t offset,
    uint32_t slots,
    const uint8_t *section_data,
    uint32_t section_size)
{
    const uint32_t dir_size = (uint32_t)directory_size_for_slots(slots);
    const size_t data_offset = offset + dir_size;
    write_u32_le(buffer + offset, dir_size);
    write_u32_le(buffer + offset + 4u, section_size);
    write_u32_le(buffer + offset + 8u, 1u);

    size_t cursor = offset + 12u;
    for (size_t i = 0; i < 5u; ++i, cursor += 4u)
        write_u32_le(buffer + cursor, i == 0u ? (slots == 100u ? 100u : 161u) : 0u);

    const size_t uncompressed_array = cursor;
    const size_t stored_array = uncompressed_array + (size_t)slots * 4u;
    const size_t id_array = stored_array + (size_t)slots * 4u;
    const size_t compression_array = id_array + (size_t)slots * 4u;
    const size_t offset_array = compression_array + (size_t)slots * 4u;
    const size_t trailing = offset_array + (size_t)slots * 4u;

    write_u32_le(buffer + uncompressed_array, section_size);
    write_u32_le(buffer + stored_array, section_size);
    write_u32_le(buffer + id_array, TEST_SECTION_ID);
    write_u32_le(buffer + compression_array, 0u);
    write_u32_le(buffer + offset_array, 0u);
    write_u32_le(buffer + trailing, 0u);

    if (section_size != 0u)
        memcpy(buffer + data_offset, section_data, section_size);
    return data_offset + section_size;
}

static void test_directory_variants(void)
{
    const uint8_t payload[TEST_DATA_BYTES] = { 0x11u, 0x22u, 0x33u, 0x44u };
    const uint32_t slot_counts[] = { 100u, 150u };

    for (size_t n = 0; n < sizeof(slot_counts) / sizeof(slot_counts[0]); ++n) {
        const size_t dir_size = directory_size_for_slots(slot_counts[n]);
        const size_t total = dir_size + sizeof(payload);
        uint8_t *file = (uint8_t *)calloc(total, 1u);
        assert(file != NULL);
        (void)write_directory(file, 0u, slot_counts[n], payload, sizeof(payload));

        StrongholdMapDirectory directory;
        assert(stronghold_map_directory_parse(file, total, 0u, &directory));
        assert(directory.slot_count == slot_counts[n]);
        assert(directory.section_count == 1u);
        assert(directory.sections[0].id == TEST_SECTION_ID);

        const uint8_t *stored = NULL;
        size_t stored_size = 0u;
        assert(stronghold_map_directory_get_section(
            file, total, 0u, &directory, TEST_SECTION_ID, &stored, &stored_size));
        assert(stored_size == sizeof(payload));
        assert(memcmp(stored, payload, sizeof(payload)) == 0);

        uint8_t decoded[TEST_DATA_BYTES] = { 0 };
        size_t decoded_size = 0u;
        bool crc_matches = false;
        assert(stronghold_map_directory_decode_section(
            file, total, 0u, &directory, TEST_SECTION_ID,
            decoded, sizeof(decoded), &decoded_size, &crc_matches));
        assert(decoded_size == sizeof(payload));
        assert(crc_matches);
        assert(memcmp(decoded, payload, sizeof(payload)) == 0);
        free(file);
    }
}

static void test_rejects_bad_ranges_and_duplicates(void)
{
    const uint8_t payload[8] = { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u };
    const size_t dir_size = directory_size_for_slots(100u);
    const size_t total = dir_size + sizeof(payload);
    uint8_t *file = (uint8_t *)calloc(total, 1u);
    assert(file != NULL);
    (void)write_directory(file, 0u, 100u, payload, sizeof(payload));

    /* A truncated section-data region must fail. */
    StrongholdMapDirectory directory;
    assert(!stronghold_map_directory_parse(file, total - 1u, 0u, &directory));

    /* Same section ID twice must fail. */
    write_u32_le(file + 8u, 2u);
    const size_t arrays = 32u;
    const size_t stored_array = arrays + 100u * 4u;
    const size_t id_array = stored_array + 100u * 4u;
    const size_t compression_array = id_array + 100u * 4u;
    const size_t offset_array = compression_array + 100u * 4u;
    write_u32_le(file + arrays + 4u, 4u);
    write_u32_le(file + stored_array + 4u, 4u);
    write_u32_le(file + id_array + 4u, TEST_SECTION_ID);
    write_u32_le(file + compression_array + 4u, 0u);
    write_u32_le(file + offset_array + 4u, 4u);
    assert(!stronghold_map_directory_parse(file, total, 0u, &directory));

    free(file);
}

static void write_sized_block(uint8_t *file, size_t *cursor, uint32_t payload_size)
{
    write_u32_le(file + *cursor, payload_size);
    *cursor += 4u;
    memset(file + *cursor, 0, payload_size);
    *cursor += payload_size;
}

static void test_container_walk(void)
{
    const size_t capacity = 8192u;
    uint8_t *file = (uint8_t *)calloc(capacity, 1u);
    assert(file != NULL);

    write_u32_le(file, 0xFFFFFFFFu);
    write_u32_le(file + 4u, TEST_PREVIEW_BYTES);
    write_u32_le(file + 8u, 513u);
    write_u32_le(file + 12u, 1u);
    write_u32_le(file + 16u, 0u);
    file[20] = 0u; /* opaque preview compressed byte; structural parser does not inflate it */

    size_t cursor = 8u + TEST_PREVIEW_BYTES;
    write_u32_le(file + cursor, 21u); /* compressed description length + 20 */
    write_u32_le(file + cursor + 4u, 0u);
    write_u32_le(file + cursor + 8u, 0u);
    write_u32_le(file + cursor + 12u, 1u);
    write_u32_le(file + cursor + 16u, 1u);
    write_u32_le(file + cursor + 20u, 0u);
    file[cursor + 24u] = 0u;
    cursor += 25u;

    write_sized_block(file, &cursor, 8u);
    write_sized_block(file, &cursor, 28u);
    write_sized_block(file, &cursor, 12u);
    write_sized_block(file, &cursor, 80u);
    write_u32_le(file + cursor, 0x12345678u);
    cursor += 4u;

    const uint8_t payload[TEST_DATA_BYTES] = { 9u, 8u, 7u, 6u };
    const size_t directory_offset = cursor;
    const size_t end = write_directory(
        file, directory_offset, 100u, payload, sizeof(payload));

    StrongholdMapContainer container;
    assert(stronghold_map_container_parse(file, end, &container));
    assert(container.directory_offset == directory_offset);
    assert(container.directory.section_count == 1u);
    assert(container.preview_uncompressed_size == 513u);
    assert(container.description_uncompressed_size == 1u);
    assert(container.reserved == 0x12345678u);

    /* A one-byte truncation invalidates the directory's declared data range. */
    assert(!stronghold_map_container_parse(file, end - 1u, &container));
    free(file);
}

int main(void)
{
    test_directory_variants();
    test_rejects_bad_ranges_and_duplicates();
    test_container_walk();
    puts("PASS: MAP directory, bounds, section extraction and container fixtures");
    return 0;
}
