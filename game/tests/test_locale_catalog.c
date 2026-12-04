#include "locale_catalog.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    TEST_ENTRY_COUNT = 2,
    TEST_DIRECTORY_OFFSET = 32,
    TEST_PAYLOAD_OFFSET = 32 + TEST_ENTRY_COUNT * 12,
    TEST_TEXT_A_BYTES = 8,  /* synthetic UTF-8 fixture */
    TEST_TEXT_B_BYTES = 16, /* synthetic UTF-8 fixture */
    TEST_PAYLOAD_BYTES = TEST_TEXT_A_BYTES + 1 + TEST_TEXT_B_BYTES + 1,
    TEST_IMAGE_BYTES = TEST_PAYLOAD_OFFSET + TEST_PAYLOAD_BYTES
};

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

static void init_fixture(uint8_t image[TEST_IMAGE_BYTES])
{
    memset(image, 0, TEST_IMAGE_BYTES);
    memcpy(image, "SHLC", 4u);
    put_u16_be(image + 4u, 1u);
    put_u16_be(image + 6u, 32u);
    put_u32_be(image + 8u, TEST_ENTRY_COUNT);
    put_u32_be(image + 12u, TEST_DIRECTORY_OFFSET);
    put_u32_be(image + 16u, TEST_PAYLOAD_OFFSET);
    put_u32_be(image + 20u, TEST_PAYLOAD_BYTES);
    put_u32_be(image + 28u, 0u);

    /* Sorted keys and offsets from the SHLC v1 Python compiler. */
    put_u32_be(image + 32u, 0x01050000u);
    put_u32_be(image + 36u, 0u);
    put_u32_be(image + 40u, TEST_TEXT_A_BYTES);
    put_u32_be(image + 44u, 0x01050001u);
    put_u32_be(image + 48u, TEST_TEXT_A_BYTES + 1u);
    put_u32_be(image + 52u, TEST_TEXT_B_BYTES);

    static const uint8_t menu[] = {
        0xD0, 0xA2, 0xD0, 0xB5, 0xD1, 0x81, 0xD1, 0x82
    };
    static const uint8_t save[] = {
        0xD0, 0xA2, 0xD0, 0xB5, 0xD1, 0x81, 0xD1, 0x82,
        0xD0, 0xBE, 0xD0, 0xB2, 0xD0, 0xB0, 0xD1, 0x8F
    };
    memcpy(image + TEST_PAYLOAD_OFFSET, menu, sizeof(menu));
    memcpy(image + TEST_PAYLOAD_OFFSET + TEST_TEXT_A_BYTES + 1u, save, sizeof(save));
    put_u32_be(image + 24u,
        stronghold_locale_crc32(image + TEST_DIRECTORY_OFFSET,
                                TEST_IMAGE_BYTES - TEST_DIRECTORY_OFFSET));
}

static void test_open_and_lookup(void)
{
    uint8_t image[TEST_IMAGE_BYTES];
    init_fixture(image);

    StrongholdLocaleCatalog catalog = {0};
    assert(stronghold_locale_catalog_open(
        image, sizeof(image), &catalog) == STRONGHOLD_SHLC_OK);
    assert(catalog.entry_count == TEST_ENTRY_COUNT);
    assert(catalog.payload_bytes == TEST_PAYLOAD_BYTES);

    const char *text = NULL;
    size_t text_bytes = 0u;
    assert(stronghold_locale_catalog_get(
        &catalog, 0x01050000u, &text, &text_bytes));
    assert(text_bytes == TEST_TEXT_A_BYTES);
    assert(strcmp(text, "Тест") == 0);

    assert(stronghold_locale_catalog_get(
        &catalog, 0x01050001u, &text, &text_bytes));
    assert(text_bytes == TEST_TEXT_B_BYTES);
    assert(strcmp(text, "Тестовая") == 0);
    assert(!stronghold_locale_catalog_get(
        &catalog, 0x01050002u, &text, &text_bytes));
}

static void test_header_directory_and_crc_fail_closed(void)
{
    uint8_t image[TEST_IMAGE_BYTES];
    StrongholdLocaleCatalog catalog = {0};
    init_fixture(image);

    image[0] = 'X';
    assert(stronghold_locale_catalog_open(image, sizeof(image), &catalog) ==
           STRONGHOLD_SHLC_BAD_MAGIC);

    init_fixture(image);
    put_u16_be(image + 4u, 2u);
    assert(stronghold_locale_catalog_open(image, sizeof(image), &catalog) ==
           STRONGHOLD_SHLC_UNSUPPORTED_VERSION);

    init_fixture(image);
    put_u32_be(image + 16u, TEST_PAYLOAD_OFFSET + 1u);
    assert(stronghold_locale_catalog_open(image, sizeof(image), &catalog) ==
           STRONGHOLD_SHLC_INVALID_DIRECTORY);

    init_fixture(image);
    image[TEST_IMAGE_BYTES - 1u] ^= 1u;
    assert(stronghold_locale_catalog_open(image, sizeof(image), &catalog) ==
           STRONGHOLD_SHLC_CRC_MISMATCH);
}

static void test_payload_utf8_and_key_order_fail_closed(void)
{
    uint8_t image[TEST_IMAGE_BYTES];
    StrongholdLocaleCatalog catalog = {0};
    init_fixture(image);

    /* Corrupt UTF-8 in first translation, then refresh CRC to reach UTF-8 validation. */
    image[TEST_PAYLOAD_OFFSET] = 0xFFu;
    put_u32_be(image + 24u,
        stronghold_locale_crc32(image + TEST_DIRECTORY_OFFSET,
                                TEST_IMAGE_BYTES - TEST_DIRECTORY_OFFSET));
    assert(stronghold_locale_catalog_open(image, sizeof(image), &catalog) ==
           STRONGHOLD_SHLC_INVALID_UTF8);

    init_fixture(image);
    put_u32_be(image + 48u, 0u); /* second string overlaps the first */
    put_u32_be(image + 24u,
        stronghold_locale_crc32(image + TEST_DIRECTORY_OFFSET,
                                TEST_IMAGE_BYTES - TEST_DIRECTORY_OFFSET));
    assert(stronghold_locale_catalog_open(image, sizeof(image), &catalog) ==
           STRONGHOLD_SHLC_INVALID_PAYLOAD);

    init_fixture(image);
    put_u32_be(image + 44u, 0x01050000u); /* duplicate key */
    put_u32_be(image + 24u,
        stronghold_locale_crc32(image + TEST_DIRECTORY_OFFSET,
                                TEST_IMAGE_BYTES - TEST_DIRECTORY_OFFSET));
    assert(stronghold_locale_catalog_open(image, sizeof(image), &catalog) ==
           STRONGHOLD_SHLC_INVALID_PAYLOAD);
}

int main(void)
{
    test_open_and_lookup();
    test_header_directory_and_crc_fail_closed();
    test_payload_utf8_and_key_order_fail_closed();
    puts("PASS: SHLC v1 endian, CRC, directory, UTF-8 and Russian lookup");
    return 0;
}
