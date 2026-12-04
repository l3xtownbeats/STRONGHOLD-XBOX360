#include "map_directory.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    TEST_SECTION_ID = 1005,
    TEST_MAP_SIZE_SECTION_ID = 1050,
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
    uint32_t section_id,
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
    write_u32_le(buffer + id_array, section_id);
    write_u32_le(buffer + compression_array, 0u);
    write_u32_le(buffer + offset_array, 0u);
    write_u32_le(buffer + trailing, 0u);

    if (section_size != 0u)
        memcpy(buffer + data_offset, section_data, section_size);
    return data_offset + section_size;
}

typedef struct {
    uint8_t bytes[256];
    size_t bit_count;
} BlastFixture;

static bool blast_fixture_bits(BlastFixture *fixture, uint32_t value, unsigned count)
{
    if (count > 24u || fixture->bit_count + count > sizeof(fixture->bytes) * 8u)
        return false;
    for (unsigned i = 0; i < count; ++i) {
        if ((value >> i) & 1u)
            fixture->bytes[fixture->bit_count >> 3] |=
                (uint8_t)(1u << (fixture->bit_count & 7u));
        ++fixture->bit_count;
    }
    return true;
}

static uint32_t fixture_crc32(const uint8_t *data, size_t size)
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

static size_t write_compressed_section_directory(
    uint8_t *file,
    const uint8_t *stored_section,
    uint32_t stored_size,
    uint32_t uncompressed_size)
{
    const uint32_t slots = 100u;
    const uint32_t dir_size = (uint32_t)directory_size_for_slots(slots);
    const size_t data_offset = dir_size;
    write_u32_le(file, dir_size);
    write_u32_le(file + 4u, stored_size);
    write_u32_le(file + 8u, 1u);

    size_t cursor = 12u;
    for (size_t i = 0; i < 5u; ++i, cursor += 4u)
        write_u32_le(file + cursor, i == 0u ? 100u : 0u);

    const size_t uncompressed_array = cursor;
    const size_t stored_array = uncompressed_array + slots * 4u;
    const size_t id_array = stored_array + slots * 4u;
    const size_t compression_array = id_array + slots * 4u;
    const size_t offset_array = compression_array + slots * 4u;
    const size_t trailing = offset_array + slots * 4u;

    write_u32_le(file + uncompressed_array, uncompressed_size);
    write_u32_le(file + stored_array, stored_size);
    write_u32_le(file + id_array, TEST_SECTION_ID);
    write_u32_le(file + compression_array, 1u);
    write_u32_le(file + offset_array, 0u);
    write_u32_le(file + trailing, 0u);
    memcpy(file + data_offset, stored_section, stored_size);
    return data_offset + stored_size;
}

static void test_compressed_section_decode(void)
{
    static const uint8_t expected[] = { 0xA1u, 0xB2u, 0xC3u, 0xD4u };
    BlastFixture compressed = { 0 };
    bool ok = blast_fixture_bits(&compressed, 0u, 8u); /* uncoded literals */
    ok = ok && blast_fixture_bits(&compressed, 4u, 8u); /* 4 KiB dictionary */
    for (size_t i = 0; ok && i < sizeof(expected); ++i) {
        ok = blast_fixture_bits(&compressed, 0u, 1u);
        ok = ok && blast_fixture_bits(&compressed, expected[i], 8u);
    }
    ok = ok && blast_fixture_bits(&compressed, 1u, 1u);
    ok = ok && blast_fixture_bits(&compressed, 0u, 7u);
    ok = ok && blast_fixture_bits(&compressed, 255u, 8u);
    assert(ok);

    const uint32_t compressed_size = (uint32_t)((compressed.bit_count + 7u) / 8u);
    const uint32_t stored_size = 12u + compressed_size;
    uint8_t stored[12u + sizeof(compressed.bytes)] = { 0 };
    write_u32_le(stored, (uint32_t)sizeof(expected));
    write_u32_le(stored + 4u, compressed_size);
    write_u32_le(stored + 8u, fixture_crc32(expected, sizeof(expected)));
    memcpy(stored + 12u, compressed.bytes, compressed_size);

    const size_t total = directory_size_for_slots(100u) + stored_size;
    uint8_t *file = (uint8_t *)calloc(total, 1u);
    assert(file != NULL);
    (void)write_compressed_section_directory(file, stored, stored_size, sizeof(expected));

    StrongholdMapDirectory directory;
    assert(stronghold_map_directory_parse(file, total, 0u, &directory));

    uint8_t output[sizeof(expected)] = { 0 };
    size_t output_size = 0u;
    bool crc_matches = false;
    assert(stronghold_map_directory_decode_section(
        file, total, 0u, &directory, TEST_SECTION_ID,
        output, sizeof(output), &output_size, &crc_matches));
    assert(output_size == sizeof(expected));
    assert(crc_matches);
    assert(memcmp(output, expected, sizeof(expected)) == 0);

    /* A corrupt inner CRC must not be accepted as a decoded section. */
    file[directory_size_for_slots(100u) + 8u] ^= 0x80u;
    output_size = 123u;
    crc_matches = true;
    assert(!stronghold_map_directory_decode_section(
        file, total, 0u, &directory, TEST_SECTION_ID,
        output, sizeof(output), &output_size, &crc_matches));
    assert(output_size == 0u);
    assert(!crc_matches);

    free(file);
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
        (void)write_directory(file, 0u, slot_counts[n], TEST_SECTION_ID,
                              payload, sizeof(payload));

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

static void test_map_size_section_1050(void)
{
    static const uint32_t valid_sizes[] = {160u, 200u, 300u, 400u};
    const size_t directory_size = directory_size_for_slots(100u);

    for (size_t i = 0u; i < sizeof(valid_sizes) / sizeof(valid_sizes[0]); ++i) {
        uint8_t payload[4] = {0u, 0u, 0u, 0u};
        write_u32_le(payload, valid_sizes[i]);
        const size_t total = directory_size + sizeof(payload);
        uint8_t *file = (uint8_t *)calloc(total, 1u);
        assert(file != NULL);
        (void)write_directory(file, 0u, 100u, TEST_MAP_SIZE_SECTION_ID,
                              payload, sizeof(payload));

        StrongholdMapDirectory directory;
        assert(stronghold_map_directory_parse(file, total, 0u, &directory));
        uint16_t actual_size = 0u;
        assert(stronghold_map_directory_get_map_size(
            file, total, 0u, &directory, &actual_size));
        assert(actual_size == valid_sizes[i]);
        free(file);
    }

    {
        uint8_t payload[4] = {0u, 0u, 0u, 0u};
        write_u32_le(payload, 250u);
        const size_t total = directory_size + sizeof(payload);
        uint8_t *file = (uint8_t *)calloc(total, 1u);
        assert(file != NULL);
        (void)write_directory(file, 0u, 100u, TEST_MAP_SIZE_SECTION_ID,
                              payload, sizeof(payload));
        StrongholdMapDirectory directory;
        assert(stronghold_map_directory_parse(file, total, 0u, &directory));
        uint16_t actual_size = UINT16_MAX;
        assert(!stronghold_map_directory_get_map_size(
            file, total, 0u, &directory, &actual_size));
        assert(actual_size == 0u);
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
    (void)write_directory(file, 0u, 100u, TEST_SECTION_ID,
                          payload, sizeof(payload));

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
    write_sized_block(file, &cursor, 12u); /* observed legacy U4 block */
    write_u32_le(file + cursor, 0x12345678u);
    cursor += 4u;

    const uint8_t payload[TEST_DATA_BYTES] = { 9u, 8u, 7u, 6u };
    const size_t directory_offset = cursor;
    const size_t end = write_directory(
        file, directory_offset, 100u, TEST_SECTION_ID,
        payload, sizeof(payload));

    StrongholdMapContainer container;
    assert(stronghold_map_container_parse(file, end, &container));
    assert(container.directory_offset == directory_offset);
    assert(container.directory.section_count == 1u);
    assert(container.preview_uncompressed_size == 513u);
    assert(container.description_uncompressed_size == 1u);
    assert(container.reserved == 0x12345678u);

    /*
     * Some campaign MAPs use an empty U4 block and place the directory
     * immediately after its zero-length prefix (without a reserved DWORD).
     */
    const size_t u4_prefix = directory_offset - 20u; /* U4 prefix + 12-byte payload + reserved DWORD */
    const size_t direct_directory = u4_prefix + 4u;
    memmove(file + direct_directory, file + directory_offset, end - directory_offset);
    write_u32_le(file + u4_prefix, 0u);
    const size_t direct_end = end - 16u;
    assert(stronghold_map_container_parse(file, direct_end, &container));
    assert(container.directory_offset == direct_directory);
    assert(container.u_block_sizes[3] == 0u);
    assert(container.reserved == 0u);

    /* A one-byte truncation invalidates the directory's declared data range. */
    assert(!stronghold_map_container_parse(file, direct_end - 1u, &container));

    /*
     * Retail campaign missions also use a compact 4-byte U4 payload,
     * followed by the reserved DWORD and the directory.
     */
    const size_t compact_directory = u4_prefix + 12u;
    memmove(file + compact_directory, file + direct_directory,
            direct_end - direct_directory);
    write_u32_le(file + u4_prefix, 4u);
    memset(file + u4_prefix + 4u, 0x5Au, 4u);
    write_u32_le(file + u4_prefix + 8u, 0u);
    const size_t compact_end = direct_end + 8u;
    assert(stronghold_map_container_parse(file, compact_end, &container));
    assert(container.directory_offset == compact_directory);
    assert(container.u_block_sizes[3] == 4u);
    assert(container.reserved == 0u);

    /*
     * mission17.map uses an 8-byte U4 payload followed by the reserved DWORD.
     */
    const size_t size8_directory = compact_directory + 4u;
    memmove(file + size8_directory, file + compact_directory,
            compact_end - compact_directory);
    write_u32_le(file + u4_prefix, 8u);
    memset(file + u4_prefix + 4u, 0xA5u, 8u);
    write_u32_le(file + u4_prefix + 12u, 0u);
    const size_t size8_end = compact_end + 4u;
    assert(stronghold_map_container_parse(file, size8_end, &container));
    assert(container.directory_offset == size8_directory);
    assert(container.u_block_sizes[3] == 8u);
    assert(container.reserved == 0u);

    free(file);
}

int main(void)
{
    test_directory_variants();
    test_compressed_section_decode();
    test_map_size_section_1050();
    test_rejects_bad_ranges_and_duplicates();
    test_container_walk();
    puts("PASS: MAP directory, bounds, section extraction and container fixtures");
    return 0;
}
