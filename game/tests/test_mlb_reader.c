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


/*
 * Mirrors the observed original-file boundary shape from Xenia telemetry:
 * header metadata says 1000, but the physical stream ends after 359 complete
 * zero-length records plus a short four-byte zero trailer. The real trailer
 * bytes still need to be checked from the private original input.
 */
static void test_declared_count_is_not_physical_record_count(void)
{
    enum {
        DECLARED_RECORD_LIMIT = 1000,
        PHYSICAL_RECORDS = 359,
        ZERO_TRAILER_BYTES = 4
    };
    uint8_t bytes[
        2u +
        PHYSICAL_RECORDS * STRONGHOLD_MLB_RECORD_HEADER_BYTES +
        ZERO_TRAILER_BYTES
    ];
    memset(bytes, 0, sizeof(bytes));
    bytes[0] = (uint8_t)(DECLARED_RECORD_LIMIT & 0xFFu);
    bytes[1] = (uint8_t)(DECLARED_RECORD_LIMIT >> 8);

    StrongholdMlbFile file = {0};
    assert(stronghold_mlb_open(bytes, sizeof(bytes), &file) == STRONGHOLD_MLB_OK);
    assert(file.header_word == DECLARED_RECORD_LIMIT);
    assert(file.record_count == PHYSICAL_RECORDS);
    assert(file.padding_bytes == ZERO_TRAILER_BYTES);

    StrongholdMlbRecord last = {0};
    const uint8_t *text = NULL;
    assert(stronghold_mlb_get_record(&file, PHYSICAL_RECORDS - 1u, &last, &text));
    assert(last.utf16_code_units == 0u);
    assert(!stronghold_mlb_get_record(&file, PHYSICAL_RECORDS, &last, &text));
}

int main(void)
{
    test_reads_records_by_physical_boundaries();
    test_header_and_record_truncation_are_rejected();
    test_invalid_utf16_and_nonzero_padding_are_rejected();
    test_declared_limit_is_enforced();
    test_declared_count_is_not_physical_record_count();
    puts("PASS: bounded MLB reader, physical record count, UTF-16LE and zero padding");
    return 0;
}
