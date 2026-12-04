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

static void init_localization_fixture(StrongholdLocalization *localization)
{
    memset(localization, 0, sizeof(*localization));
    memset(fixture_records, 0, sizeof(fixture_records));

    set_record(5u, 0u);                                      /* Exit */
    set_record(TEST_FIRST_SECTION_8 + 301u, 1u);             /* Credits */
    set_record(TEST_FIRST_SECTION_8 + 286u, 2u);             /* Tutorial */
    set_record(TEST_FIRST_SECTION_8 + 226u, 3u);             /* Combat */
    set_record(TEST_FIRST_SECTION_8 + 227u, 4u);             /* Economy */
    set_record(TEST_FIRST_SECTION_8 + 228u, 5u);             /* Map editor */
    set_record(TEST_FIRST_SECTION_8 + 229u, 6u);             /* Load game */
    set_record(TEST_FIRST_SECTION_74 + 24u, 7u);             /* Settings */

    localization->has_tex = true;
    localization->tex.bytes = fixture_text;
    localization->tex.byte_count = sizeof(fixture_text);
    localization->tex.records = fixture_records;
    localization->tex.record_count = TEST_RECORD_COUNT;
    localization->tex.encoding = STRONGHOLD_TEX_ENCODING_UTF16LE;
    localization->tex.sections[5u] = (StrongholdTexSectionRange){
        .first_record = 0u, .record_count = TEST_SECTION_5_RECORDS
    };
    localization->tex.sections[8u] = (StrongholdTexSectionRange){
        .first_record = TEST_FIRST_SECTION_8, .record_count = TEST_SECTION_8_RECORDS
    };
    localization->tex.sections[74u] = (StrongholdTexSectionRange){
        .first_record = TEST_FIRST_SECTION_74, .record_count = TEST_SECTION_74_RECORDS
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

static void test_original_frontend_button_layouts(void)
{
    static const uint16_t expected_x[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        123u, 433u, 708u, 186u, 345u, 504u, 663u, 750u
    };
    static const uint16_t expected_y[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        515u, 594u, 528u, 212u, 212u, 212u, 212u, 415u
    };
    static const uint8_t expected_frame[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        68u, 77u, 72u, 15u, 32u, 49u, 66u, 88u
    };
    static const uint8_t expected_glare[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        0u, 0u, 0u, 1u, 18u, 35u, 52u, 0u
    };
    static const uint8_t expected_order[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        0u, 0u, 0u, 0u, 1u, 2u, 3u, 0u
    };
    static const bool expected_has_glare[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        false, false, false, true, true, true, true, false
    };
    static const StrongholdMainMenuAtlas expected_atlas[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END,
        STRONGHOLD_MAIN_MENU_ATLAS_INTERFACE_BUTTONS,
        STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END,
        STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END,
        STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END,
        STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END,
        STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END,
        STRONGHOLD_MAIN_MENU_ATLAS_INTERFACE_BUTTONS
    };

    for (unsigned item = 0u;
         item < (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT;
         ++item) {
        StrongholdMainMenuButtonLayout layout = {0};
        assert(stronghold_main_menu_button_layout(
            (StrongholdMainMenuItem)item, &layout));
        assert(layout.x == expected_x[item]);
        assert(layout.y == expected_y[item]);
        assert(layout.atlas == expected_atlas[item]);
        assert(layout.inactive_frame == expected_frame[item]);
        assert(layout.glare_first_frame == expected_glare[item]);
        assert(layout.glare_order == expected_order[item]);
        assert(layout.has_glare == expected_has_glare[item]);
    }

    StrongholdMainMenuButtonLayout layout = {0};
    assert(!stronghold_main_menu_button_layout(
        STRONGHOLD_MAIN_MENU_ITEM_COUNT, &layout));
    assert(!stronghold_main_menu_button_layout(
        STRONGHOLD_MAIN_MENU_EXIT, NULL));
}

static void test_exact_main_menu_sprite_rects(void)
{
    static const StrongholdMainMenuSpriteRect expected[
        STRONGHOLD_MAIN_MENU_ITEM_COUNT
    ][2] = {
        { { 1u, 1u, 180u, 180u, 68u }, { 182u, 1u, 180u, 180u, 69u } },
        { { 363u, 1u, 137u, 76u, 77u }, { 501u, 1u, 137u, 76u, 78u } },
        { { 639u, 1u, 180u, 180u, 72u }, { 820u, 1u, 180u, 180u, 73u } },
        { { 1u, 182u, 180u, 180u, 15u }, { 182u, 182u, 180u, 180u, 16u } },
        { { 363u, 182u, 180u, 180u, 32u }, { 544u, 182u, 180u, 180u, 33u } },
        { { 725u, 182u, 180u, 180u, 49u }, { 1u, 363u, 180u, 180u, 50u } },
        { { 182u, 363u, 180u, 180u, 66u }, { 363u, 363u, 180u, 180u, 67u } },
        { { 544u, 363u, 91u, 91u, 88u }, { 636u, 363u, 91u, 91u, 89u } }
    };

    for (unsigned item = 0u;
         item < (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT;
         ++item) {
        for (unsigned state = 0u; state < 2u; ++state) {
            StrongholdMainMenuSpriteRect rect = {0};
            assert(stronghold_main_menu_sprite_rect(
                (StrongholdMainMenuItem)item, state != 0u, &rect));
            assert(rect.x == expected[item][state].x);
            assert(rect.y == expected[item][state].y);
            assert(rect.width == expected[item][state].width);
            assert(rect.height == expected[item][state].height);
            assert(rect.source_entry == expected[item][state].source_entry);
        }
    }

    StrongholdMainMenuSpriteRect rect = {0};
    assert(!stronghold_main_menu_sprite_rect(
        STRONGHOLD_MAIN_MENU_ITEM_COUNT, false, &rect));
    assert(!stronghold_main_menu_sprite_rect(
        STRONGHOLD_MAIN_MENU_EXIT, true, NULL));
}

static void test_focus_ring_navigation_and_wraparound(void)
{
    assert(stronghold_main_menu_focus_step(
        STRONGHOLD_MAIN_MENU_EXIT, -1) == STRONGHOLD_MAIN_MENU_SETTINGS);
    assert(stronghold_main_menu_focus_step(
        STRONGHOLD_MAIN_MENU_SETTINGS, 1) == STRONGHOLD_MAIN_MENU_EXIT);
    assert(stronghold_main_menu_focus_step(
        STRONGHOLD_MAIN_MENU_TUTORIAL, 1) == STRONGHOLD_MAIN_MENU_COMBAT);
    assert(stronghold_main_menu_focus_step(
        STRONGHOLD_MAIN_MENU_COMBAT, -1) == STRONGHOLD_MAIN_MENU_TUTORIAL);
    assert(stronghold_main_menu_focus_step(
        STRONGHOLD_MAIN_MENU_ITEM_COUNT, 1) == STRONGHOLD_MAIN_MENU_EXIT);
    assert(stronghold_main_menu_focus_step(
        STRONGHOLD_MAIN_MENU_EXIT, 0) == STRONGHOLD_MAIN_MENU_EXIT);
}

static void test_runtime_lookup_routes_every_item_to_its_record(void)
{
    static const char expected[STRONGHOLD_MAIN_MENU_ITEM_COUNT] = {
        'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'
    };
    StrongholdLocalization localization = {0};
    init_localization_fixture(&localization);

    for (unsigned item = 0u;
         item < (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT;
         ++item) {
        char output[8] = {0};
        size_t written = 0u;
        assert(stronghold_main_menu_text_get_utf8(
            &localization, (StrongholdMainMenuItem)item,
            output, sizeof(output), &written));
        assert(written == 1u);
        assert(output[0] == expected[item]);
        assert(output[1] == '\0');
    }

    char output[8] = "stale";
    size_t written = 99u;
    assert(!stronghold_main_menu_text_get_utf8(
        &localization, STRONGHOLD_MAIN_MENU_ITEM_COUNT,
        output, sizeof(output), &written));
    assert(output[0] == '\0');
    assert(written == 0u);
}

int main(void)
{
    test_sourcehold_semantic_keys();
    test_original_frontend_button_layouts();
    test_exact_main_menu_sprite_rects();
    test_focus_ring_navigation_and_wraparound();
    test_runtime_lookup_routes_every_item_to_its_record();
    puts("PASS: all eight Stronghold main-menu labels resolve through HD TEX section/index keys");
    return 0;
}
