#include "../localization.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    TEX_FIXTURE_SECTION_BYTES = 16u,
    TEX_FIXTURE_BYTES = STRONGHOLD_TEX_HEADER_BYTES +
        STRONGHOLD_TEX_FILE_SECTION_COUNT * TEX_FIXTURE_SECTION_BYTES
};

static void put_u16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void put_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static uint8_t *make_tex_fixture(void)
{
    uint8_t *bytes = (uint8_t *)calloc(1u, TEX_FIXTURE_BYTES);
    if (bytes == NULL)
        return NULL;

    for (uint32_t index = 0u; index < STRONGHOLD_TEX_OFFSET_COUNT; ++index)
        put_u32(bytes + (size_t)index * 4u, index * 8u);

    for (uint16_t section = 0u;
         section < STRONGHOLD_TEX_FILE_SECTION_COUNT;
         ++section) {
        const size_t offset = STRONGHOLD_TEX_HEADER_BYTES +
            (size_t)section * TEX_FIXTURE_SECTION_BYTES;
        put_u16(bytes + offset, (uint16_t)'A');
        put_u16(bytes + offset + 2u, (uint16_t)'B');
        put_u16(bytes + offset + 4u, 0u);
        put_u16(bytes + offset + 6u, 0u);
    }

    /* Section 0: ЖЯ. */
    put_u16(bytes + 1000u, 0x0416u);
    put_u16(bytes + 1002u, 0x042Fu);
    put_u16(bytes + 1004u, 0u);

    /* Main menu section 5: Выход. */
    const uint8_t menu_text[] = {
        0x12u, 0x04u, /* В */
        0x4Bu, 0x04u, /* ы */
        0x45u, 0x04u, /* х */
        0x3Eu, 0x04u, /* о */
        0x34u, 0x04u  /* д */
    };
    memcpy(bytes + 1000u + 5u * TEX_FIXTURE_SECTION_BYTES,
           menu_text, sizeof(menu_text));
    put_u16(bytes + 1000u + 5u * TEX_FIXTURE_SECTION_BYTES +
            sizeof(menu_text), 0u);
    put_u16(bytes + 1000u + 5u * TEX_FIXTURE_SECTION_BYTES +
            sizeof(menu_text) + 2u, 0u);
    return bytes;
}

/* One Cyrillic record plus one complete empty record and a four-byte tail. */
static const uint8_t mlb_fixture[] = {
    0xE8u, 0x03u,
    0x00u, 0x00u, 0x03u, 0x00u,
    0x00u, 0x00u, 0x01u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u,
    0x00u, 0x00u,
    0x02u, 0x00u, 0x00u, 0x00u,
    0x16u, 0x04u, 0x2Fu, 0x04u,
    0x00u, 0x00u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u
};

static void test_lookup_and_audit(void)
{
    uint8_t *tex_bytes = make_tex_fixture();
    assert(tex_bytes != NULL);

    StrongholdLocalization localization = {0};
    assert(stronghold_localization_open(
        tex_bytes, TEX_FIXTURE_BYTES,
        mlb_fixture, sizeof(mlb_fixture),
        &localization) == STRONGHOLD_LOCALIZATION_OK);

    char utf8[64];
    size_t written = 0u;
    assert(stronghold_localization_get_tex_utf8(
        &localization, STRONGHOLD_TEX_COPYRIGHT, 0u,
        utf8, sizeof(utf8), &written));
    assert(strcmp(utf8, "ЖЯ") == 0 && written == 4u);

    size_t menu_index = UINT32_MAX;
    assert(stronghold_localization_get_first_russian_tex_utf8(
        &localization, STRONGHOLD_TEX_MAIN_MENU,
        utf8, sizeof(utf8), &menu_index));
    assert(strcmp(utf8, "Выход") == 0 && menu_index == 0u);

    uint32_t selected_record = UINT32_MAX;
    assert(stronghold_localization_find_russian_tex_utf8(
        &localization, STRONGHOLD_TEX_MAIN_MENU, 0u, 1,
        utf8, sizeof(utf8), &selected_record));
    assert(strcmp(utf8, "Выход") == 0 && selected_record == 0u);

    /* A bounded preview may end only after a complete UTF-8 code point. */
    char short_preview[6] = {0};
    assert(stronghold_localization_find_russian_tex_utf8(
        &localization, STRONGHOLD_TEX_MAIN_MENU, 0u, 1,
        short_preview, sizeof(short_preview), &selected_record));
    assert(strcmp(short_preview, "Вы") == 0 && selected_record == 0u);

    assert(stronghold_localization_find_russian_tex_utf8(
        &localization, STRONGHOLD_TEX_MAIN_MENU, 0u, -1,
        utf8, sizeof(utf8), &selected_record));
    assert(strcmp(utf8, "Выход") == 0 && selected_record == 0u);
    assert(!stronghold_localization_find_russian_tex_utf8(
        &localization, STRONGHOLD_TEX_FILE_SECTION_COUNT,
        0u, 1, utf8, sizeof(utf8), NULL));

    assert(stronghold_localization_get_mlb_utf8(
        &localization, 0u, utf8, sizeof(utf8), &written));
    assert(strcmp(utf8, "ЖЯ") == 0 && written == 4u);

    uint32_t mlb_index = UINT32_MAX;
    assert(stronghold_localization_get_first_russian_mlb_utf8(
        &localization, utf8, sizeof(utf8), &mlb_index));
    assert(strcmp(utf8, "ЖЯ") == 0 && mlb_index == 0u);

    assert(stronghold_localization_find_russian_mlb_utf8(
        &localization, 0u, 1, utf8, sizeof(utf8), &mlb_index));
    assert(strcmp(utf8, "ЖЯ") == 0 && mlb_index == 0u);
    assert(stronghold_localization_find_russian_mlb_utf8(
        &localization, 1u, -1, utf8, sizeof(utf8), &mlb_index));
    assert(strcmp(utf8, "ЖЯ") == 0 && mlb_index == 0u);

    /* Long MLB strings remain discoverable; previews stop at UTF-8 boundaries. */
    char short_mlb_preview[3] = {0};
    assert(stronghold_localization_find_russian_mlb_utf8(
        &localization, 0u, 1,
        short_mlb_preview, sizeof(short_mlb_preview), &mlb_index));
    assert(strcmp(short_mlb_preview, "Ж") == 0 && mlb_index == 0u);
    char too_small[4] = {0};
    assert(stronghold_localization_get_first_russian_mlb_utf8(
        &localization, too_small, sizeof(too_small), NULL));
    assert(strcmp(too_small, "Ж") == 0);

    StrongholdLocalizationAudit audit = {0};
    assert(stronghold_localization_audit(&localization, &audit));
    assert(audit.tex_records == localization.tex.record_count);
    assert(audit.tex_nonempty_records > 0u);
    assert(audit.tex_cyrillic_records >= 2u);
    assert(audit.tex_sections_with_cyrillic >= 2u);
    assert(audit.mlb_records == 2u);
    assert(audit.mlb_nonempty_records == 1u);
    assert(audit.mlb_empty_records == 1u);
    assert(audit.mlb_cyrillic_records == 1u);

    stronghold_localization_close(&localization);
    free(tex_bytes);
}

static void test_partial_tables_and_invalid_sources(void)
{
    uint8_t *tex_bytes = make_tex_fixture();
    assert(tex_bytes != NULL);
    StrongholdLocalization localization = {0};

    assert(stronghold_localization_open(
        tex_bytes, TEX_FIXTURE_BYTES, NULL, 0u,
        &localization) == STRONGHOLD_LOCALIZATION_OK);
    assert(localization.has_tex && !localization.has_mlb);
    char utf8[32];
    assert(!stronghold_localization_get_mlb_utf8(
        &localization, 0u, utf8, sizeof(utf8), NULL));
    stronghold_localization_close(&localization);

    assert(stronghold_localization_open(
        NULL, 0u, mlb_fixture, sizeof(mlb_fixture),
        &localization) == STRONGHOLD_LOCALIZATION_OK);
    assert(!localization.has_tex && localization.has_mlb);
    assert(!stronghold_localization_get_tex_utf8(
        &localization, 0u, 0u, utf8, sizeof(utf8), NULL));
    stronghold_localization_close(&localization);

    assert(stronghold_localization_open(
        NULL, 0u, NULL, 0u, &localization) ==
        STRONGHOLD_LOCALIZATION_INVALID_ARGUMENT);

    free(tex_bytes);
}

int main(void)
{
    test_lookup_and_audit();
    test_partial_tables_and_invalid_sources();
    puts("PASS: localization lookup, UTF-8 conversion, per-section audit and partial resources");
    return 0;
}
