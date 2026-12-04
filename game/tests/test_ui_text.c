#include "ui_text.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    TEST_ENTRY_COUNT = 4u,
    TEST_HEADER_BYTES = 32u,
    TEST_DIRECTORY_BYTES = TEST_ENTRY_COUNT * 12u,
    TEST_PAYLOAD_OFFSET = TEST_HEADER_BYTES + TEST_DIRECTORY_BYTES,
    TEST_IMAGE_CAPACITY = 512u
};

static uint8_t fixture[TEST_IMAGE_CAPACITY];
static size_t fixture_bytes;

static void put_u16_be(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)(value >> 8);
    bytes[1] = (uint8_t)value;
}

static void put_u32_be(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)(value >> 24);
    bytes[1] = (uint8_t)(value >> 16);
    bytes[2] = (uint8_t)(value >> 8);
    bytes[3] = (uint8_t)value;
}

static void make_fixture(void)
{
    static const uint32_t keys[TEST_ENTRY_COUNT] = {
        0x01050000u, /* Основные настройки */
        0x0105000Bu, /* Одиночная игра */
        0x0108008Eu, /* Выход */
        0x014F0002u  /* Главное меню */
    };
    static const char *const values[TEST_ENTRY_COUNT] = {
        "Основные настройки",
        "Одиночная игра",
        "Выход",
        "Главное меню"
    };

    memset(fixture, 0, sizeof(fixture));
    size_t payload_bytes = 0u;
    for (size_t i = 0u; i < TEST_ENTRY_COUNT; ++i)
        payload_bytes += strlen(values[i]) + 1u;

    fixture_bytes = TEST_PAYLOAD_OFFSET + payload_bytes;
    assert(fixture_bytes <= sizeof(fixture));

    memcpy(fixture, "SHLC", 4u);
    put_u16_be(fixture + 4u, 1u);
    put_u16_be(fixture + 6u, TEST_HEADER_BYTES);
    put_u32_be(fixture + 8u, TEST_ENTRY_COUNT);
    put_u32_be(fixture + 12u, TEST_HEADER_BYTES);
    put_u32_be(fixture + 16u, TEST_PAYLOAD_OFFSET);
    put_u32_be(fixture + 20u, (uint32_t)payload_bytes);
    put_u32_be(fixture + 28u, 0u);

    size_t payload_offset = 0u;
    for (size_t i = 0u; i < TEST_ENTRY_COUNT; ++i) {
        const size_t entry_offset = TEST_HEADER_BYTES + i * 12u;
        const size_t text_bytes = strlen(values[i]);
        put_u32_be(fixture + entry_offset, keys[i]);
        put_u32_be(fixture + entry_offset + 4u, (uint32_t)payload_offset);
        put_u32_be(fixture + entry_offset + 8u, (uint32_t)text_bytes);
        memcpy(fixture + TEST_PAYLOAD_OFFSET + payload_offset,
               values[i], text_bytes);
        fixture[TEST_PAYLOAD_OFFSET + payload_offset + text_bytes] = 0u;
        payload_offset += text_bytes + 1u;
    }

    put_u32_be(fixture + 24u,
        stronghold_locale_crc32(
            fixture + TEST_HEADER_BYTES, fixture_bytes - TEST_HEADER_BYTES));
}

static void expect_text(
    const StrongholdLocaleCatalog *catalog,
    StrongholdUiTextId id,
    const char *expected)
{
    const char *actual = NULL;
    size_t actual_bytes = 0u;
    assert(stronghold_ui_text_get(catalog, id, &actual, &actual_bytes));
    assert(actual != NULL);
    assert(actual_bytes == strlen(expected));
    assert(strcmp(actual, expected) == 0);
}

static void test_semantic_key_registry(void)
{
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_MAIN_MENU) == 0x014F0002u);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_CONTINUE) == 0x01500002u);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_LOAD_GAME) == 0x01500005u);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_SINGLE_PLAYER) == 0x0105000Bu);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_MULTIPLAYER) == 0x01050002u);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_SETTINGS) == 0x01050000u);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_EXIT) == 0x0108008Eu);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_BACK) == 0x01050012u);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_START_MISSION) == 0x0105000Du);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_END_GAME) == 0x0105000Eu);
    assert(stronghold_ui_text_key(STRONGHOLD_UI_TEXT_COUNT) == 0u);
    assert(stronghold_ui_text_key((StrongholdUiTextId)-1) == 0u);
}

static void test_catalog_lookups(void)
{
    make_fixture();
    StrongholdLocaleCatalog catalog = {0};
    assert(stronghold_locale_catalog_open(fixture, fixture_bytes, &catalog) ==
           STRONGHOLD_SHLC_OK);

    expect_text(&catalog, STRONGHOLD_UI_TEXT_SETTINGS, "Основные настройки");
    expect_text(&catalog, STRONGHOLD_UI_TEXT_SINGLE_PLAYER, "Одиночная игра");
    expect_text(&catalog, STRONGHOLD_UI_TEXT_EXIT, "Выход");
    expect_text(&catalog, STRONGHOLD_UI_TEXT_MAIN_MENU, "Главное меню");

    const char *missing_text = NULL;
    size_t missing_bytes = 0u;
    assert(!stronghold_ui_text_get(
        &catalog, STRONGHOLD_UI_TEXT_LOAD_GAME, &missing_text, &missing_bytes));
    assert(!stronghold_ui_text_get(
        &catalog, STRONGHOLD_UI_TEXT_COUNT, &missing_text, &missing_bytes));
}

int main(void)
{
    test_semantic_key_registry();
    test_catalog_lookups();
    puts("PASS: Stronghold UI semantic keys resolve verified Russian SHLC entries");
    return 0;
}
