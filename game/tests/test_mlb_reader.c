#include "mlb_reader.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* header_word=1000; two records: one Russian string and one empty slot. */
static const uint8_t valid_mlb[] = {
    0xE8, 0x03,
    0x00, 0x00, 0x03, 0x00, /* field_0 = 0x00030000 */
    0x00, 0x00, 0x01, 0x00, /* field_1 = 0x00010000 */
    0x00, 0x00, 0x00, 0x00, /* field_2 */
    0x00, 0x00,             /* flags */
    0x02, 0x00, 0x00, 0x00, /* UTF-16 code units = 2 */
    0x16, 0x04, 0x2F, 0x04, /* U+0416 U+042F: ЖЯ */
    /* A complete empty record is distinct from the partial zero padding. */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00
};

static void test_reads_records_by_physical_boundaries(void)
{
    StrongholdMlbFile file = {0};
    assert(stronghold_mlb_open(valid_mlb, sizeof(valid_mlb), &file) == STRONGHOLD_MLB_OK);
    assert(file.header_word == 1000u);
    assert(file.record_count == 2u);
    assert(file.padding_bytes == 4u);

    StrongholdMlbRecord record = {0};
    const uint8_t *text = NULL;
    assert(stronghold_mlb_get_record(&file, 0u, &record, &text));
    assert(record.field_0 == 0x00030000u);
    assert(record.field_1 == 0x00010000u);
    assert(record.field_2 == 0u);
    assert(record.flags == 0u);
    assert(record.utf16_code_units == 2u);
    assert(text[0] == 0x16u && text[1] == 0x04u);
    assert(text[2] == 0x2Fu && text[3] == 0x04u);

    assert(stronghold_mlb_get_record(&file, 1u, &record, &text));
    assert(record.utf16_code_units == 0u);
    assert(!stronghold_mlb_get_record(&file, 2u, &record, &text));
}

static void test_header_and_record_truncation_are_rejected(void)
{
    StrongholdMlbFile file = {0};
    assert(stronghold_mlb_open(valid_mlb, 1u, &file) ==
           STRONGHOLD_MLB_TRUNCATED_FILE_HEADER);
    uint8_t bad_padding[2u + 17u] = {0xE8u, 0x03u};
    bad_padding[sizeof(bad_padding) - 1u] = 0x01u;
    assert(stronghold_mlb_open(bad_padding, sizeof(bad_padding), &file) ==
           STRONGHOLD_MLB_INVALID_PADDING);

    uint8_t truncated[sizeof(valid_mlb)];
    memcpy(truncated, valid_mlb, sizeof(truncated));
    truncated[16] = 0x03u; /* request 3 code units; only 1 is present */
    assert(stronghold_mlb_open(truncated, 2u + 18u + 2u, &file) ==
           STRONGHOLD_MLB_TRUNCATED_TEXT);
}

static void test_invalid_utf16_and_nonzero_padding_are_rejected(void)
{
    uint8_t malformed[sizeof(valid_mlb)];
    StrongholdMlbFile file = {0};

    memcpy(malformed, valid_mlb, sizeof(malformed));
    malformed[20] = 0x00u;
    malformed[21] = 0xD8u; /* unpaired high surrogate */
    assert(stronghold_mlb_open(malformed, sizeof(malformed), &file) ==
           STRONGHOLD_MLB_INVALID_UTF16);

    memcpy(malformed, valid_mlb, sizeof(malformed));
    malformed[sizeof(malformed) - 1u] = 0x01u;
    assert(stronghold_mlb_open(malformed, sizeof(malformed), &file) ==
           STRONGHOLD_MLB_INVALID_PADDING);
}

static void test_declared_limit_is_enforced(void)
{
    uint8_t malformed[sizeof(valid_mlb)];
    memcpy(malformed, valid_mlb, sizeof(malformed));
    malformed[0] = 0x01u;
    malformed[1] = 0x00u;
    StrongholdMlbFile file = {0};
    assert(stronghold_mlb_open(malformed, sizeof(malformed), &file) ==
           STRONGHOLD_MLB_RECORD_LIMIT_EXCEEDED);
}

static void test_empty_database_is_rejected(void)
{
    uint8_t empty_file[2u + 16u] = {0xE8u, 0x03u};
    StrongholdMlbFile file = {0};
    assert(stronghold_mlb_open(
        empty_file, sizeof(empty_file), &file) == STRONGHOLD_MLB_NO_RECORDS);
}


/*
 * Synthetic boundary fixture matching the latest audited localized Stronghold HD MLB:
 * 384 physical records, 209 populated Cyrillic records, 175 empty records,
 * 37,298 UTF-16 code units, and 16 preserved zero-padding bytes.
 *
 * This reproduces the real file's structural profile and byte length without
 * embedding proprietary game text or claiming byte-for-byte source validation.
 */
static void test_hd_localized_runtime_shape(void)
{
    enum {
        DECLARED_RECORD_LIMIT = 1000,
        PHYSICAL_RECORDS = 384,
        POPULATED_RECORDS = 209,
        EMPTY_RECORDS = 175,
        LONG_RECORDS = 161,
        SHORT_TEXT_UNITS = 180,
        LONG_TEXT_UNITS = 178,
        TOTAL_TEXT_UNITS = 37298,
        HD_PADDING_BYTES = 16
    };
    uint8_t bytes[
        2u +
        PHYSICAL_RECORDS * STRONGHOLD_MLB_RECORD_HEADER_BYTES +
        TOTAL_TEXT_UNITS * 2u +
        HD_PADDING_BYTES
    ];
    memset(bytes, 0, sizeof(bytes));
    bytes[0] = (uint8_t)(DECLARED_RECORD_LIMIT & 0xFFu);
    bytes[1] = (uint8_t)(DECLARED_RECORD_LIMIT >> 8);

    size_t offset = 2u;
    uint32_t populated = 0u;
    uint32_t empty = 0u;
    uint32_t text_units_total = 0u;
    for (uint32_t index = 0u; index < PHYSICAL_RECORDS; ++index) {
        const uint32_t units = index < POPULATED_RECORDS
            ? (index < LONG_RECORDS ? LONG_TEXT_UNITS : SHORT_TEXT_UNITS)
            : 0u;
        bytes[offset + 14u] = (uint8_t)(units & 0xFFu);
        bytes[offset + 15u] = (uint8_t)((units >> 8) & 0xFFu);
        bytes[offset + 16u] = (uint8_t)((units >> 16) & 0xFFu);
        bytes[offset + 17u] = (uint8_t)((units >> 24) & 0xFFu);
        offset += STRONGHOLD_MLB_RECORD_HEADER_BYTES;

        if (units == 0u) {
            ++empty;
            continue;
        }
        ++populated;
        text_units_total += units;
        for (uint32_t unit = 0u; unit < units; ++unit) {
            bytes[offset++] = 0x10u; /* U+0410 CYRILLIC CAPITAL LETTER A */
            bytes[offset++] = 0x04u;
        }
    }

    assert(populated == POPULATED_RECORDS);
    assert(empty == EMPTY_RECORDS);
    assert(text_units_total == TOTAL_TEXT_UNITS);
    assert(offset == sizeof(bytes) - HD_PADDING_BYTES);
    assert(sizeof(bytes) == 81526u);

    StrongholdMlbFile file = {0};
    assert(stronghold_mlb_open(bytes, sizeof(bytes), &file) == STRONGHOLD_MLB_OK);
    assert(file.header_word == DECLARED_RECORD_LIMIT);
    assert(file.record_count == PHYSICAL_RECORDS);
    assert(file.padding_bytes == HD_PADDING_BYTES);
    assert(file.records_end_offset == sizeof(bytes) - HD_PADDING_BYTES);

    uint32_t parsed_populated = 0u;
    uint32_t parsed_empty = 0u;
    uint32_t parsed_text_units = 0u;
    for (uint32_t index = 0u; index < PHYSICAL_RECORDS; ++index) {
        StrongholdMlbRecord record = {0};
        const uint8_t *text = NULL;
        assert(stronghold_mlb_get_record(&file, index, &record, &text));
        const uint32_t expected_units = index < POPULATED_RECORDS
            ? (index < LONG_RECORDS ? LONG_TEXT_UNITS : SHORT_TEXT_UNITS)
            : 0u;
        assert(record.utf16_code_units == expected_units);
        if (expected_units == 0u) {
            ++parsed_empty;
            continue;
        }
        ++parsed_populated;
        parsed_text_units += record.utf16_code_units;
        for (uint32_t unit = 0u; unit < record.utf16_code_units; ++unit) {
            assert(text[(size_t)unit * 2u] == 0x10u);
            assert(text[(size_t)unit * 2u + 1u] == 0x04u);
        }
    }

    assert(parsed_populated == POPULATED_RECORDS);
    assert(parsed_empty == EMPTY_RECORDS);
    assert(parsed_text_units == TOTAL_TEXT_UNITS);

    StrongholdMlbRecord last = {0};
    const uint8_t *text = NULL;
    assert(!stronghold_mlb_get_record(&file, PHYSICAL_RECORDS, &last, &text));
}

int main(void)
{
    test_reads_records_by_physical_boundaries();
    test_header_and_record_truncation_are_rejected();
    test_invalid_utf16_and_nonzero_padding_are_rejected();
    test_declared_limit_is_enforced();
    test_empty_database_is_rejected();
    test_hd_localized_runtime_shape();
    puts("PASS: bounded MLB reader, physical record count, UTF-16LE and zero padding");
    return 0;
}
