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
    assert(file.record_count == STRONGHOLD_TEX_FILE_SECTION_COUNT + 1u);
    assert(file.sections[STRONGHOLD_TEX_MAIN_MENU].record_count == 1u);

    StrongholdTexRecord record = {0};
    const uint8_t *text = NULL;
    char utf8[32];
    size_t written = 0u;

    assert(stronghold_tex_get_record(
        &file, STRONGHOLD_TEX_COPYRIGHT, 0u, &record, &text));
    assert(record.code_units == 2u);
    assert(stronghold_tex_record_has_cyrillic(&file, &record, text));
    assert(stronghold_tex_record_to_utf8(
        &file, &record, text, utf8, sizeof(utf8), &written));
    assert(strcmp(utf8, "ЖЯ") == 0 && written == 4u);

    assert(stronghold_tex_get_record(
        &file, STRONGHOLD_TEX_MONTHS, 0u, &record, &text));
    assert(stronghold_tex_record_to_utf8(
        &file, &record, text, utf8, sizeof(utf8), &written));
    assert(strcmp(utf8, "Русь") == 0);

    assert(STRONGHOLD_TEX_MULTIPLAYER_REVISION_CHECK == 229);
    assert(STRONGHOLD_TEX_KNOWN_SECTION_COUNT == 230);
    assert(file.sections[230].record_count == 1u);
    assert(!stronghold_tex_get_record(&file, 249u, 0u, &record, &text));

    stronghold_tex_close(&file);
    free(bytes);
}


static void test_cp1251_widened_hd_source(void)
{
    static const uint8_t main_menu[] = {
        0xC3u, 0xEBu, 0xE0u, 0xE2u, 0xEDu, 0xEEu,
        0xE5u, 0x20u, 0xECu, 0xE5u, 0xEDu, 0xFEu
    };
    static const uint8_t january[] = { 0xDFu, 0xEDu, 0xE2u, 0xE0u, 0xF0u, 0xFCu };
    static const uint8_t february[] = { 0xD4u, 0xE5u, 0xE2u, 0xF0u, 0xE0u, 0xEBu, 0xFCu };
    static const uint8_t march[] = { 0xCCu, 0xE0u, 0xF0u, 0xF2u };
    static const uint8_t april[] = { 0xC0u, 0xEFu, 0xF0u, 0xE5u, 0xEBu, 0xFCu };
    static const uint8_t june[] = { 0xC8u, 0xFEu, 0xEDu, 0xFCu };
    static const uint8_t july[] = { 0xC8u, 0xFEu, 0xEBu, 0xFCu };
    static const uint8_t august[] = { 0xC0u, 0xE2u, 0xE3u, 0xF3u, 0xF1u, 0xF2u };
    static const struct { const uint8_t *bytes; size_t count; } strings[8] = {
        { main_menu, sizeof(main_menu) }, { january, sizeof(january) },
        { february, sizeof(february) }, { march, sizeof(march) },
        { april, sizeof(april) }, { june, sizeof(june) },
        { july, sizeof(july) }, { august, sizeof(august) }
    };

    size_t data_bytes = 5u * 4u + 8u;
    for (size_t i = 0u; i < 8u; ++i)
        data_bytes += strings[i].count * 2u + 4u;
    assert((data_bytes & 1u) == 0u);
    const size_t total_bytes = STRONGHOLD_TEX_HEADER_BYTES + data_bytes;
    uint8_t *bytes = (uint8_t *)calloc(1u, total_bytes);
    assert(bytes != NULL);

    const uint32_t final_units = (uint32_t)(data_bytes / 2u);
    for (uint32_t i = 0u; i < STRONGHOLD_TEX_OFFSET_COUNT; ++i)
        put_u32_le(bytes + (size_t)i * 4u, i < 6u ? 0u : final_units);

    size_t cursor = STRONGHOLD_TEX_HEADER_BYTES;
    for (size_t i = 0u; i < 5u; ++i) {
        put_u16_le(bytes + cursor, 0u);
        put_u16_le(bytes + cursor + 2u, 0u);
        cursor += 4u;
    }
    for (size_t i = 0u; i < 8u; ++i) {
        for (size_t j = 0u; j < strings[i].count; ++j) {
            put_u16_le(bytes + cursor, strings[i].bytes[j]);
            cursor += 2u;
        }
        put_u16_le(bytes + cursor, 0u);
        put_u16_le(bytes + cursor + 2u, 0u);
        cursor += 4u;
    }
    assert(cursor + 8u == total_bytes);

    StrongholdTexFile file = {0};
    assert(stronghold_tex_open(bytes, total_bytes, &file) == STRONGHOLD_TEX_OK);
    assert(file.record_count == 13u);
    assert(file.encoding == STRONGHOLD_TEX_ENCODING_CP1251_WIDENED);
    assert(file.cyrillic_record_count == 8u);
    assert(file.sections[STRONGHOLD_TEX_MAIN_MENU].record_count == 13u);

    StrongholdTexRecord record = {0};
    const uint8_t *text = NULL;
    char utf8[64];
    assert(stronghold_tex_get_record(
        &file, STRONGHOLD_TEX_MAIN_MENU, 5u, &record, &text));
    assert(stronghold_tex_record_has_cyrillic(&file, &record, text));
    assert(stronghold_tex_record_to_utf8(
        &file, &record, text, utf8, sizeof(utf8), NULL));
    assert(strcmp(utf8, "Главное меню") == 0);

    assert(stronghold_tex_get_record(
        &file, STRONGHOLD_TEX_MAIN_MENU, 6u, &record, &text));
    assert(stronghold_tex_record_to_utf8(
        &file, &record, text, utf8, sizeof(utf8), NULL));
    assert(strcmp(utf8, "Январь") == 0);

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

    /* Make offset table non-monotonic. */
    put_u32_le(bytes + 4u, 9u);
    put_u32_le(bytes + 8u, 8u);
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) ==
           STRONGHOLD_TEX_INVALID_OFFSETS);
    put_u32_le(bytes + 4u, 8u);
    put_u32_le(bytes + 8u, 16u);

    /* An unpaired high surrogate in the first string must fail closed. */
    put_u16_le(bytes + 1000u, 0xD800u);
    put_u16_le(bytes + 1002u, 0x0041u);
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) ==
           STRONGHOLD_TEX_INVALID_UTF16);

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

    free(bytes);

    bytes = make_fixture();
    assert(bytes != NULL);
    assert(stronghold_tex_open(bytes, FIXTURE_SIZE, &file) == STRONGHOLD_TEX_OK);
    StrongholdTexRecord record = {0};
    const uint8_t *text = NULL;
    char too_small[4];
    assert(stronghold_tex_get_record(&file, 0u, 0u, &record, &text));
    assert(!stronghold_tex_record_to_utf8(
        &file, &record, text, too_small, sizeof(too_small), NULL));
    stronghold_tex_close(&file);
    free(bytes);
}

int main(void)
{
    test_named_section_indices_and_utf8();
    test_cp1251_widened_hd_source();
    test_bounds_and_malformed_utf16();
    test_truncated_string_and_utf8_capacity();
    puts("PASS: sh.tex parser, UTF-16LE/CP1251-widened text, Cyrillic UTF-8 and bounds");
    return 0;
}
