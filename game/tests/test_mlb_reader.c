#include "mlb_reader.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    TEST_HEADER_BYTES = 2u,
    TEST_RECORD_HEADER_BYTES = 18u,
    TEST_PADDING_BYTES = 16u,
    TEST_CAPACITY = 512u
};

static uint8_t fixture[TEST_CAPACITY];
static size_t fixture_bytes;
static size_t record_offsets[3];

static void put_u16_le(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

static void put_u32_le(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
}

static size_t append_record(
    uint8_t *image,
    size_t offset,
    uint32_t id_a,
    uint32_t id_b,
    uint32_t id_c,
    uint16_t flags,
    const uint16_t *text,
    size_t text_units)
{
    put_u32_le(image + offset, id_a);
    put_u32_le(image + offset + 4u, id_b);
    put_u32_le(image + offset + 8u, id_c);
    put_u16_le(image + offset + 12u, flags);
    put_u32_le(image + offset + 14u, (uint32_t)text_units);
    offset += TEST_RECORD_HEADER_BYTES;

    for (size_t i = 0u; i < text_units; ++i) {
        put_u16_le(image + offset, text[i]);
        offset += 2u;
    }
    return offset;
}

static void make_fixture(void)
{
    static const uint16_t text[] = {
        0x0422, 0x0435, 0x0441, 0x0442, 0x043E, 0x0432, 0x0430, 0x044F,
        0x0020, 0x0441, 0x0442, 0x0440, 0x043E, 0x043A, 0x0430
    };
    static const uint16_t emoji[] = { 0xD83D, 0xDE00 };

    memset(fixture, 0, sizeof(fixture));
    put_u16_le(fixture, STRONGHOLD_MLB_HEADER_MARKER);

    size_t cursor = TEST_HEADER_BYTES;
    record_offsets[0] = cursor;
    cursor = append_record(fixture, cursor, 0x11u, 0x22u, 0x33u, 0u, NULL, 0u);
    record_offsets[1] = cursor;
    cursor = append_record(fixture, cursor, 0x44u, 0x55u, 0x66u, 7u,
                           text, sizeof(text) / sizeof(text[0]));
    record_offsets[2] = cursor;
    cursor = append_record(fixture, cursor, 0x77u, 0x88u, 0x99u, 0u,
                           emoji, sizeof(emoji) / sizeof(emoji[0]));
    fixture_bytes = cursor + TEST_PADDING_BYTES;
}

static void test_open_and_record_lookup(void)
{
    make_fixture();
    StrongholdMlbCatalog catalog = {0};
    assert(stronghold_mlb_catalog_open(
        fixture, fixture_bytes, &catalog) == STRONGHOLD_MLB_OK);
    assert(catalog.record_count == 3u);
    assert(catalog.records_end == fixture_bytes - TEST_PADDING_BYTES);

    StrongholdMlbRecord record = {0};
    assert(stronghold_mlb_catalog_get(&catalog, 0u, &record));
    assert(record.record_index == 0u);
    assert(record.id_a == 0x11u && record.id_b == 0x22u && record.id_c == 0x33u);
    assert(record.text_units == 0u && record.text_bytes == 0u);

    assert(stronghold_mlb_catalog_get(&catalog, 1u, &record));
    assert(record.record_index == 1u);
    assert(record.id_a == 0x44u && record.id_b == 0x55u && record.id_c == 0x66u);
    assert(record.flags == 7u);
    assert(record.text_units == 15u);

    char text[64];
    size_t text_bytes = 0u;
    assert(stronghold_mlb_record_to_utf8(&record, text, sizeof(text), &text_bytes));
    assert(strcmp(text, "Тестовая строка") == 0);
    assert(text_bytes == strlen("Тестовая строка"));

    assert(stronghold_mlb_catalog_get(&catalog, 2u, &record));
    assert(stronghold_mlb_record_to_utf8(&record, text, sizeof(text), &text_bytes));
    assert(strcmp(text, "😀") == 0);
    assert(text_bytes == 4u);

    assert(!stronghold_mlb_catalog_get(&catalog, 3u, &record));
    assert(!stronghold_mlb_catalog_get(NULL, 0u, &record));
}

static void test_rejects_invalid_marker_padding_and_record(void)
{
    StrongholdMlbCatalog catalog = {0};

    make_fixture();
    fixture[0] = 0u;
    assert(stronghold_mlb_catalog_open(
        fixture, fixture_bytes, &catalog) == STRONGHOLD_MLB_BAD_HEADER);

    make_fixture();
    fixture[fixture_bytes - 1u] = 0x7Fu;
    assert(stronghold_mlb_catalog_open(
        fixture, fixture_bytes, &catalog) == STRONGHOLD_MLB_BAD_PADDING);

    make_fixture();
    put_u32_le(fixture + record_offsets[1] + 14u, UINT32_MAX);
    assert(stronghold_mlb_catalog_open(
        fixture, fixture_bytes, &catalog) == STRONGHOLD_MLB_INVALID_RECORD);

    make_fixture();
    put_u16_le(fixture + record_offsets[1] + TEST_RECORD_HEADER_BYTES, 0xD800u);
    assert(stronghold_mlb_catalog_open(
        fixture, fixture_bytes, &catalog) == STRONGHOLD_MLB_INVALID_UTF16);

    make_fixture();
    assert(stronghold_mlb_catalog_open(
        fixture, fixture_bytes - 1u, &catalog) != STRONGHOLD_MLB_OK);
    assert(stronghold_mlb_catalog_open(
        fixture, STRONGHOLD_MLB_MAX_FILE_BYTES + 1u, &catalog) ==
        STRONGHOLD_MLB_FILE_TOO_LARGE);
    assert(stronghold_mlb_catalog_open(
        NULL, fixture_bytes, &catalog) == STRONGHOLD_MLB_INVALID_ARGUMENT);
}

static void test_utf8_capacity_fails_closed(void)
{
    make_fixture();
    StrongholdMlbCatalog catalog = {0};
    assert(stronghold_mlb_catalog_open(
        fixture, fixture_bytes, &catalog) == STRONGHOLD_MLB_OK);

    StrongholdMlbRecord record = {0};
    assert(stronghold_mlb_catalog_get(&catalog, 1u, &record));
    char too_small[4];
    size_t bytes = 99u;
    assert(!stronghold_mlb_record_to_utf8(
        &record, too_small, sizeof(too_small), &bytes));
    assert(bytes == 0u);
    assert(too_small[0] == '\0');
}

int main(void)
{
    test_open_and_record_lookup();
    test_rejects_invalid_marker_padding_and_record();
    test_utf8_capacity_fails_closed();
    puts("PASS: HD MLB marker, physical records, empty slots, UTF-16LE, UTF-8 and bounds");
    return 0;
}
