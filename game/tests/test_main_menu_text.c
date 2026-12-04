#include "main_menu_text.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    TEST_SECTION_5_RECORDS = 6u,
    TEST_SECTION_8_RECORDS = 302u,
    TEST_SECTION_74_RECORDS = 25u,
    TEST_FIRST_SECTION_8 = TEST_SECTION_5_RECORDS,
    TEST_FIRST_SECTION_74 = TEST_SECTION_5_RECORDS + TEST_SECTION_8_RECORDS,
    TEST_RECORD_COUNT = TEST_SECTION_5_RECORDS +
        TEST_SECTION_8_RECORDS + TEST_SECTION_74_RECORDS
};

static const uint8_t fixture_text[] = {
    'A', 0u, 'B', 0u, 'C', 0u, 'D', 0u,
    'E', 0u, 'F', 0u, 'G', 0u, 'H', 0u
};
static StrongholdTexRecord fixture_records[TEST_RECORD_COUNT];

static void set_record(uint32_t record_index, uint32_t text_index)
{
    fixture_records[record_index] = (StrongholdTexRecord){
        .byte_offset = text_index * 2u,
        .code_units = 1u,
        .encoding = STRONGHOLD_TEX_ENCODING_UTF16LE
    };
}

static void init_locale_fixture(StrongholdLocaleRuntime *locale)
{
    memset(locale, 0, sizeof(*locale));
    for (uint32_t i = 0u; i < TEST_RECORD_COUNT; ++i) {
        fixture_records[i] = (StrongholdTexRecord){
            .byte_offset = 0u,
            .code_units = 0u,
            .encoding = STRONGHOLD_TEX_ENCODING_UTF16LE
        };
    }

    set_record(5u, 0u);                                      /* Exit */
    set_record(TEST_FIRST_SECTION_8 + 301u, 1u);              /* Credits */
    set_record(TEST_FIRST_SECTION_8 + 286u, 2u);              /* Tutorial */
    set_record(TEST_FIRST_SECTION_8 + 226u, 3u);              /* Combat */
    set_record(TEST_FIRST_SECTION_8 + 227u, 4u);              /* Economy */
    set_record(TEST_FIRST_SECTION_8 + 228u, 5u);              /* Map editor */
    set_record(TEST_FIRST_SECTION_8 + 229u, 6u);              /* Load game */
    set_record(TEST_FIRST_SECTION_74 + 24u, 7u);              /* Settings */

    locale->open = true;
    locale->tex.bytes = fixture_text;
    locale->tex.byte_count = sizeof(fixture_text);
    locale->tex.records = fixture_records;
    locale->tex.record_count = TEST_RECORD_COUNT;
    locale->tex.sections[5u] = (StrongholdTexSectionRange){
        .first_record = 0u,
        .record_count = TEST_SECTION_5_RECORDS
    };
    locale->tex.sections[8u] = (StrongholdTexSectionRange){
        .first_record = TEST_FIRST_SECTION_8,
        .record_count = TEST_SECTION_8_RECORDS
    };
    locale->tex.sections[74u] = (StrongholdTexSectionRange){
        .first_record = TEST_FIRST_SECTION_74,
        .record_count = TEST_SECTION_74_RECORDS
    };
}

static void test_sourcehold_semantic_keys(void)
{
    static const uint16_t expected_sections[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        5u, 8u, 8u, 8u, 8u, 8u, 8u, 74u
    };
    static const uint32_t expected_indices[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        5u, 301u, 286u, 226u, 227u, 228u, 229u, 24u
    };

    for (unsigned item = 0u;
         item < (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT;
         ++item) {
        uint16_t section = UINT16_MAX;
        uint32_t index = UINT32_MAX;
        assert(stronghold_main_menu_text_key(
            (StrongholdMainMenuItem)item, &section, &index));
        assert(section == expected_sections[item]);
        assert(index == expected_indices[item]);
    }

    uint16_t section = 0u;
    uint32_t index = 0u;
    assert(!stronghold_main_menu_text_key(
        STRONGHOLD_MAIN_MENU_ITEM_COUNT, &section, &index));
    assert(!stronghold_main_menu_text_key(
        (StrongholdMainMenuItem)-1, &section, &index));
    assert(!stronghold_main_menu_text_key(
        STRONGHOLD_MAIN_MENU_EXIT, NULL, &index));
    assert(!stronghold_main_menu_text_key(
        STRONGHOLD_MAIN_MENU_EXIT, &section, NULL));
}

static void test_runtime_lookup_routes_each_item_to_its_source_record(void)
{
    static const char expected[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'
    };
    StrongholdLocaleRuntime locale = {0};
    init_locale_fixture(&locale);

    for (unsigned item = 0u;
         item < (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT;
         ++item) {
        char output[8] = {0};
        size_t written = 0u;
        assert(stronghold_main_menu_text_get_utf8(
            &locale, (StrongholdMainMenuItem)item,
            output, sizeof(output), &written));
        assert(written == 1u);
        assert(output[0] == expected[item]);
        assert(output[1] == '\0');
    }

    char output[8] = "stale";
    size_t written = 99u;
    assert(!stronghold_main_menu_text_get_utf8(
        &locale, STRONGHOLD_MAIN_MENU_ITEM_COUNT,
        output, sizeof(output), &written));
    assert(output[0] == '\0');
    assert(written == 0u);
}

int main(void)
{
    test_sourcehold_semantic_keys();
    test_runtime_lookup_routes_each_item_to_its_source_record();
    puts("PASS: all eight Stronghold main-menu labels resolve through HD TEX section/index keys");
    return 0;
}
