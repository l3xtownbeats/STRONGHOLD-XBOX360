#include "dialog_text.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    TEST_MAIN_MENU_RECORDS = 16u,
    TEST_GAME_OPTIONS_RECORDS = 29u,
    TEST_MISSION_NAMES_RECORDS = 27u,
    TEST_FIRST_GAME_OPTIONS = TEST_MAIN_MENU_RECORDS,
    TEST_FIRST_MISSION_NAMES =
        TEST_MAIN_MENU_RECORDS + TEST_GAME_OPTIONS_RECORDS,
    TEST_RECORD_COUNT =
        TEST_MAIN_MENU_RECORDS + TEST_GAME_OPTIONS_RECORDS +
        TEST_MISSION_NAMES_RECORDS
};

static uint8_t fixture_text[TEST_RECORD_COUNT * 2u];
static StrongholdTexRecord fixture_records[TEST_RECORD_COUNT];

static void set_record(uint32_t record_index, uint8_t value)
{
    fixture_text[record_index * 2u] = value;
    fixture_text[record_index * 2u + 1u] = 0u;
    fixture_records[record_index] = (StrongholdTexRecord){
        .byte_offset = record_index * 2u,
        .code_units = 1u
    };
}

static void init_locale_fixture(StrongholdLocaleRuntime *locale)
{
    memset(locale, 0, sizeof(*locale));
    memset(fixture_text, 0, sizeof(fixture_text));
    for (uint32_t i = 0u; i < TEST_RECORD_COUNT; ++i)
        set_record(i, (uint8_t)'Z');

    /* T_MAIN_MENU (section 5): quit title at 5, campaign picker title at 15. */
    set_record(5u, (uint8_t)'A');
    set_record(15u, (uint8_t)'G');

    /* T_GAME_OPTIONS (section 74): yes/no, load title, save/date column names. */
    set_record(TEST_FIRST_GAME_OPTIONS + 2u, (uint8_t)'D');
    set_record(TEST_FIRST_GAME_OPTIONS + 22u, (uint8_t)'B');
    set_record(TEST_FIRST_GAME_OPTIONS + 23u, (uint8_t)'C');
    set_record(TEST_FIRST_GAME_OPTIONS + 27u, (uint8_t)'E');
    set_record(TEST_FIRST_GAME_OPTIONS + 28u, (uint8_t)'F');

    /* T_MISSION_NAMES (section 197): indices 1..21 military; 22..26 economic. */
    for (uint32_t mission = 1u; mission <= 26u; ++mission)
        set_record(TEST_FIRST_MISSION_NAMES + mission, (uint8_t)('a' + mission - 1u));

    locale->open = true;
    locale->tex.bytes = fixture_text;
    locale->tex.byte_count = sizeof(fixture_text);
    locale->tex.records = fixture_records;
    locale->tex.record_count = TEST_RECORD_COUNT;
    locale->tex.encoding = STRONGHOLD_TEX_ENCODING_UTF16LE;
    locale->tex.sections[STRONGHOLD_TEX_MAIN_MENU] = (StrongholdTexSectionRange){
        .first_record = 0u,
        .record_count = TEST_MAIN_MENU_RECORDS
    };
    locale->tex.sections[STRONGHOLD_TEX_GAME_OPTIONS] = (StrongholdTexSectionRange){
        .first_record = TEST_FIRST_GAME_OPTIONS,
        .record_count = TEST_GAME_OPTIONS_RECORDS
    };
    locale->tex.sections[STRONGHOLD_TEX_MISSION_NAMES] = (StrongholdTexSectionRange){
        .first_record = TEST_FIRST_MISSION_NAMES,
        .record_count = TEST_MISSION_NAMES_RECORDS
    };
}

static void test_runtime_dialog_labels(void)
{
    static const char expected[STRONGHOLD_DIALOG_TEXT_COUNT] = {
        'A', 'B', 'C', 'D', 'E', 'F', 'G'
    };
    StrongholdLocaleRuntime locale = {0};
    init_locale_fixture(&locale);

    for (unsigned id = 0u; id < (unsigned)STRONGHOLD_DIALOG_TEXT_COUNT; ++id) {
        char output[8] = {0};
        size_t written = 0u;
        assert(stronghold_dialog_text_get_utf8(
            &locale, (StrongholdDialogTextId)id,
            output, sizeof(output), &written));
        assert(written == 1u);
        assert(output[0] == expected[id]);
        assert(output[1] == '\0');
    }

    char output[8] = "stale";
    size_t written = 99u;
    assert(!stronghold_dialog_text_get_utf8(
        &locale, STRONGHOLD_DIALOG_TEXT_COUNT,
        output, sizeof(output), &written));
    assert(output[0] == '\0');
    assert(written == 0u);
}

static void test_military_and_economic_campaign_mission_names(void)
{
    StrongholdLocaleRuntime locale = {0};
    init_locale_fixture(&locale);

    for (uint32_t mission = 1u; mission <= 21u; ++mission) {
        char output[8] = {0};
        size_t written = 0u;
        assert(stronghold_military_mission_name_get_utf8(
            &locale, mission, output, sizeof(output), &written));
        assert(written == 1u);
        assert(output[0] == (char)('a' + mission - 1u));
        assert(output[1] == '\0');
    }

    for (uint32_t mission = 1u; mission <= 5u; ++mission) {
        char output[8] = {0};
        size_t written = 0u;
        assert(stronghold_economic_mission_name_get_utf8(
            &locale, mission, output, sizeof(output), &written));
        assert(written == 1u);
        assert(output[0] == (char)('a' + 20u + mission));
        assert(output[1] == '\0');
    }

    char output[8] = "stale";
    size_t written = 99u;
    assert(!stronghold_military_mission_name_get_utf8(
        &locale, 0u, output, sizeof(output), &written));
    assert(output[0] == '\0' && written == 0u);
    strcpy(output, "stale");
    written = 99u;
    assert(!stronghold_military_mission_name_get_utf8(
        &locale, 22u, output, sizeof(output), &written));
    assert(output[0] == '\0' && written == 0u);

    strcpy(output, "stale");
    written = 99u;
    assert(!stronghold_economic_mission_name_get_utf8(
        &locale, 0u, output, sizeof(output), &written));
    assert(output[0] == '\0' && written == 0u);
    strcpy(output, "stale");
    written = 99u;
    assert(!stronghold_economic_mission_name_get_utf8(
        &locale, 6u, output, sizeof(output), &written));
    assert(output[0] == '\0' && written == 0u);
}

int main(void)
{
    test_runtime_dialog_labels();
    test_military_and_economic_campaign_mission_names();
    puts("PASS: Stronghold exit/load/combat dialogs and 21 military and five economic mission names resolve through TEX keys");
    return 0;
}
