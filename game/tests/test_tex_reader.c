#include "tex_reader.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    FIXTURE_SECTION_BYTES = 16,
    FIXTURE_SIZE = STRONGHOLD_TEX_HEADER_BYTES +
                   STRONGHOLD_TEX_FILE_SECTION_COUNT * FIXTURE_SECTION_BYTES
};

static void put_u16_le(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void put_u32_le(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static uint8_t *make_fixture(void)
{
    uint8_t *bytes = (uint8_t *)calloc(1u, FIXTURE_SIZE);
    if (bytes == NULL)
        return NULL;

    for (uint32_t i = 0u; i < STRONGHOLD_TEX_OFFSET_COUNT; ++i)
        put_u32_le(bytes + (size_t)i * 4u, i * 8u);
    for (uint16_t section = 0u;
         section < STRONGHOLD_TEX_FILE_SECTION_COUNT;
         ++section) {
        const size_t offset = STRONGHOLD_TEX_HEADER_BYTES +
                              (size_t)section * FIXTURE_SECTION_BYTES;
        put_u16_le(bytes + offset + 0u, 0x0041u);
        put_u16_le(bytes + offset + 2u, 0x0042u);
        put_u16_le(bytes + offset + 4u, 0u);
        put_u16_le(bytes + offset + 6u, 0u);
    }

    /* Section 0: ЖЯ, section 1: Русь, section 2: two empty records. */
    put_u16_le(bytes + 1000u + 0u, 0x0416u);
    put_u16_le(bytes + 1000u + 2u, 0x042Fu);
    put_u16_le(bytes + 1000u + 4u, 0u);

    put_u16_le(bytes + 1016u + 0u, 0x0420u);
    put_u16_le(bytes + 1016u + 2u, 0x0443u);
    put_u16_le(bytes + 1016u + 4u, 0x0441u);
    put_u16_le(bytes + 1016u + 6u, 0x044C);
    put_u16_le(bytes + 1016u + 8u, 0u);
    put_u16_le(bytes + 1016u + 10u, 0u);

    /* Unaligned empty-string case is represented by a four-byte record;
       zero tail produces one additional empty record under the legacy loop. */
    memset(bytes + 1032u, 0, FIXTURE_SECTION_BYTES);
    return bytes;
}

static void test_named_section_indices_and_utf8(void)
{
    uint8_t *bytes = make_fixture();
    assert(bytes != NULL);
    StrongholdTexFile file = {0};
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) == STRONGHOLD_TEX_OK);
    assert(file.failure_status == STRONGHOLD_TEX_OK);
    assert(file.failure_section == UINT16_MAX);
    assert(file.failure_byte_offset == 0u);
    assert(file.encoding == STRONGHOLD_TEX_ENCODING_UTF16LE);
    assert(file.record_count == STRONGHOLD_TEX_FILE_SECTION_COUNT + 1u);
    assert(file.sections[STRONGHOLD_TEX_MAIN_MENU].record_count == 1u);

    StrongholdTexRecord record = {0};
    const uint8_t *text = NULL;
    char utf8[32];
    size_t written = 0u;

    assert(stronghold_tex_get_record(
        &file, STRONGHOLD_TEX_COPYRIGHT, 0u, &record, &text));
    assert(record.code_units == 2u);
    assert(stronghold_tex_record_has_cyrillic(&record, text));
    assert(stronghold_tex_record_to_utf8(
        &record, text, utf8, sizeof(utf8), &written));
    assert(strcmp(utf8, "ЖЯ") == 0 && written == 4u);

    assert(stronghold_tex_get_record(
        &file, STRONGHOLD_TEX_MONTHS, 0u, &record, &text));
    assert(stronghold_tex_record_to_utf8(
        &record, text, utf8, sizeof(utf8), &written));
    assert(strcmp(utf8, "Русь") == 0);

    assert(STRONGHOLD_TEX_MULTIPLAYER_REVISION_CHECK == 229);
    assert(STRONGHOLD_TEX_KNOWN_SECTION_COUNT == 230);
    assert(file.sections[230].record_count == 1u);
    assert(!stronghold_tex_get_record(&file, 249u, 0u, &record, &text));

    stronghold_tex_close(&file);
    free(bytes);
}

static void test_bounds_and_malformed_utf16(void)
{
    uint8_t *bytes = make_fixture();
    assert(bytes != NULL);
    StrongholdTexFile file = {0};

    assert(stronghold_tex_open(bytes, 999u, &file) ==
           STRONGHOLD_TEX_TRUNCATED_HEADER);
    assert(file.failure_status == STRONGHOLD_TEX_TRUNCATED_HEADER);
    assert(file.failure_section == UINT16_MAX);
    assert(file.failure_byte_offset == 999u);

    /* Make offset table non-monotonic. */
    put_u32_le(bytes + 4u, 9u);
    put_u32_le(bytes + 8u, 8u);
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) ==
           STRONGHOLD_TEX_INVALID_OFFSETS);
    assert(file.failure_status == STRONGHOLD_TEX_INVALID_OFFSETS);
    assert(file.failure_section == UINT16_MAX);
    assert(file.failure_byte_offset == 4u);
    put_u32_le(bytes + 4u, 8u);
    put_u32_le(bytes + 8u, 16u);

    /* An unpaired high surrogate in the first string must fail closed. */
    put_u16_le(bytes + 1000u, 0xD800u);
    put_u16_le(bytes + 1002u, 0x0041u);
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) ==
           STRONGHOLD_TEX_INVALID_UTF16);
    assert(file.failure_status == STRONGHOLD_TEX_INVALID_UTF16);
    assert(file.failure_section == 0u);
    assert(file.failure_byte_offset == STRONGHOLD_TEX_HEADER_BYTES);
    assert(strcmp(stronghold_tex_status_name(file.failure_status),
                  "INVALID_UTF16") == 0);

    free(bytes);
}

static void test_cp1251_widened_russian_table(void)
{
    uint8_t *bytes = make_fixture();
    assert(bytes != NULL);

    /* Remove native Unicode Cyrillic from the fixture. */
    for (size_t i = 0u; i < 2u; ++i)
        put_u16_le(bytes + 1000u + i * 2u, (uint16_t)('A' + i));
    for (size_t i = 0u; i < 4u; ++i)
        put_u16_le(bytes + 1016u + i * 2u, (uint16_t)('A' + i));

    /*
     * Eight separate records with the CP1251-widened spelling of "Январь".
     * Widened values are one-byte CP1251 code points stored as LE uint16s.
     */
    const uint8_t cp1251[] = {0xDFu, 0xEDu, 0xE2u, 0xE0u, 0xF0u, 0xFCu};
    for (uint16_t section = 10u; section < 18u; ++section) {
        const size_t start = STRONGHOLD_TEX_HEADER_BYTES +
            (size_t)section * FIXTURE_SECTION_BYTES;
        for (size_t i = 0u; i < sizeof(cp1251); ++i)
            put_u16_le(bytes + start + i * 2u, cp1251[i]);
        if (section == 10u) {
            /* Preserve a Unicode em dash inside an otherwise CP1251 table. */
            put_u16_le(bytes + start + 12u, 0x2014u);
            put_u16_le(bytes + start + 14u, 0u);
        } else {
            put_u16_le(bytes + start + sizeof(cp1251) * 2u, 0u);
            put_u16_le(bytes + start + sizeof(cp1251) * 2u + 2u, 0u);
        }
    }

    StrongholdTexFile file = {0};
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) == STRONGHOLD_TEX_OK);
    assert(file.encoding == STRONGHOLD_TEX_ENCODING_CP1251_WIDENED);

    StrongholdTexRecord record = {0};
    const uint8_t *text = NULL;
    char utf8[32];
    assert(stronghold_tex_get_record(&file, 10u, 0u, &record, &text));
    assert(record.encoding == STRONGHOLD_TEX_ENCODING_CP1251_WIDENED);
    assert(stronghold_tex_record_has_cyrillic(&record, text));
    assert(record.code_units == 7u);
    assert(stronghold_tex_record_to_utf8(
        &record, text, utf8, sizeof(utf8), NULL));
    assert(strcmp(utf8, "Январь—") == 0);

    stronghold_tex_close(&file);
    free(bytes);
}

static void test_terminal_record_without_extra_separator(void)
{
    uint8_t *bytes = make_fixture();
    assert(bytes != NULL);

    /*
     * The original installed sh.tex has sections whose last UTF-16 NUL is
     * exactly the final WORD in the section; there is no second zero WORD.
     * Keep this case at a real section boundary, not in the middle of data.
     */
    const uint16_t section = 107u;
    const size_t section_start = STRONGHOLD_TEX_HEADER_BYTES +
        (size_t)section * FIXTURE_SECTION_BYTES;
    const size_t section_end = section_start + FIXTURE_SECTION_BYTES;
    const char expected[] = "LASTEND";
    for (size_t i = 0u; i < sizeof(expected) - 1u; ++i)
        put_u16_le(bytes + section_start + i * 2u, (uint16_t)expected[i]);
    put_u16_le(bytes + section_end - 2u, 0u);

    StrongholdTexFile file = {0};
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) == STRONGHOLD_TEX_OK);
    assert(file.sections[section].record_count == 1u);

    StrongholdTexRecord record = {0};
    const uint8_t *text = NULL;
    char utf8[32];
    assert(stronghold_tex_get_record(&file, section, 0u, &record, &text));
    assert(record.code_units == sizeof(expected) - 1u);
    assert(stronghold_tex_record_to_utf8(
        &record, text, utf8, sizeof(utf8), NULL));
    assert(strcmp(utf8, expected) == 0);

    stronghold_tex_close(&file);
    free(bytes);
}

static void test_truncated_string_and_utf8_capacity(void)
{
    uint8_t *bytes = make_fixture();
    assert(bytes != NULL);
    StrongholdTexFile file = {0};

    /* Replace the first record and padding with non-terminating UTF-16 words. */
    for (size_t i = 1000u; i < 1016u; i += 2u)
        put_u16_le(bytes + i, 0x0041u);
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) ==
           STRONGHOLD_TEX_TRUNCATED_STRING);
    assert(file.failure_status == STRONGHOLD_TEX_TRUNCATED_STRING);
    assert(file.failure_section == 0u);
    assert(file.failure_byte_offset == STRONGHOLD_TEX_HEADER_BYTES);

    free(bytes);

    bytes = make_fixture();
    assert(bytes != NULL);
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) == STRONGHOLD_TEX_OK);
    StrongholdTexRecord record = {0};
    const uint8_t *text = NULL;
    char too_small[4];
    assert(stronghold_tex_get_record(&file, 0u, 0u, &record, &text));
    assert(!stronghold_tex_record_to_utf8(
        &record, text, too_small, sizeof(too_small), NULL));
    stronghold_tex_close(&file);
    free(bytes);
}

int main(void)
{
    test_named_section_indices_and_utf8();
    test_bounds_and_malformed_utf16();
    test_cp1251_widened_russian_table();
    test_terminal_record_without_extra_separator();
    test_truncated_string_and_utf8_capacity();
    puts("PASS: sh.tex 249-section parser, UTF-16LE, Cyrillic UTF-8 and bounds");
    return 0;
}
