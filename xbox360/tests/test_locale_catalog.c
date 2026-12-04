#include "locale_catalog.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    TEST_ENTRIES = 2,
    TEST_DIRECTORY_OFFSET = 32,
    TEST_PAYLOAD_OFFSET = 56,
    TEST_PAYLOAD_BYTES = 20,
    TEST_TOTAL_BYTES = 76
};

static uint8_t fixture[TEST_TOTAL_BYTES];

static void write_u16_be(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)(value >> 8);
    bytes[1] = (uint8_t)value;
}

static void write_u32_be(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)(value >> 24);
    bytes[1] = (uint8_t)(value >> 16);
    bytes[2] = (uint8_t)(value >> 8);
    bytes[3] = (uint8_t)value;
}

static uint32_t crc32_test(const uint8_t *bytes, size_t length)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t index = 0u; index < length; ++index) {
        crc ^= bytes[index];
        for (uint32_t bit = 0u; bit < 8u; ++bit) {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static void make_fixture(void)
{
    static const uint8_t first[] = {
        0xD0, 0x9F, 0xD1, 0x80, 0xD0, 0xB8,
        0xD0, 0xB2, 0xD0, 0xB5, 0xD1, 0x82
    }; /* Привет */
    static const uint8_t second[] = {
        0xD0, 0x9C, 0xD0, 0xB8, 0xD1, 0x80
    }; /* Мир */

    memset(fixture, 0, sizeof(fixture));
    memcpy(fixture, "SHLC", 4u);
    write_u16_be(fixture + 4u, 1u);
    write_u16_be(fixture + 6u, STRONGHOLD_LOCALE_HEADER_BYTES);
    write_u32_be(fixture + 8u, TEST_ENTRIES);
    write_u32_be(fixture + 12u, TEST_DIRECTORY_OFFSET);
    write_u32_be(fixture + 16u, TEST_PAYLOAD_OFFSET);
    write_u32_be(fixture + 20u, TEST_PAYLOAD_BYTES);
    write_u32_be(fixture + 28u, 0u);

    write_u32_be(fixture + 32u, 0x01050000u);
    write_u32_be(fixture + 36u, 0u);
    write_u32_be(fixture + 40u, (uint32_t)sizeof(first));
    write_u32_be(fixture + 44u, 0x01050001u);
    write_u32_be(fixture + 48u, 13u);
    write_u32_be(fixture + 52u, (uint32_t)sizeof(second));

    memcpy(fixture + TEST_PAYLOAD_OFFSET, first, sizeof(first));
    fixture[TEST_PAYLOAD_OFFSET + sizeof(first)] = 0u;
    memcpy(fixture + TEST_PAYLOAD_OFFSET + 13u, second, sizeof(second));
    fixture[TEST_PAYLOAD_OFFSET + 19u] = 0u;
    write_u32_be(fixture + 24u,
        crc32_test(fixture + TEST_DIRECTORY_OFFSET,
                   TEST_TOTAL_BYTES - TEST_DIRECTORY_OFFSET));
}

static void test_valid_lookup(void)
{
    make_fixture();
    StrongholdLocaleCatalog catalog = { 0 };
    assert(stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture)));
    assert(stronghold_locale_catalog_count(&catalog) == TEST_ENTRIES);
    assert(strcmp(stronghold_locale_catalog_get(
        &catalog, stronghold_locale_tex_key(5u, 0u)), "Привет") == 0);
    assert(strcmp(stronghold_locale_catalog_get(
        &catalog, stronghold_locale_tex_key(5u, 1u)), "Мир") == 0);
    assert(stronghold_locale_catalog_get(
        &catalog, stronghold_locale_tex_key(5u, 2u)) == NULL);
    assert(stronghold_locale_catalog_get(NULL, 0u) == NULL);
    stronghold_locale_catalog_close(&catalog);
    assert(stronghold_locale_catalog_count(&catalog) == 0u);
}

static void test_rejects_corruption(void)
{
    StrongholdLocaleCatalog catalog = { 0 };
    make_fixture();
    fixture[TEST_TOTAL_BYTES - 1u] ^= 1u;
    assert(!stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture)));
    assert(catalog.bytes == NULL);

    make_fixture();
    fixture[5] = 2u;
    assert(!stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture)));

    make_fixture();
    write_u32_be(fixture + 44u, 0x01050000u);
    write_u32_be(fixture + 24u,
        crc32_test(fixture + TEST_DIRECTORY_OFFSET,
                   TEST_TOTAL_BYTES - TEST_DIRECTORY_OFFSET));
    assert(!stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture)));

    make_fixture();
    write_u32_be(fixture + 36u, 1u);
    write_u32_be(fixture + 24u,
        crc32_test(fixture + TEST_DIRECTORY_OFFSET,
                   TEST_TOTAL_BYTES - TEST_DIRECTORY_OFFSET));
    assert(!stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture)));

    make_fixture();
    fixture[TEST_PAYLOAD_OFFSET] = 0xC0u;
    write_u32_be(fixture + 24u,
        crc32_test(fixture + TEST_DIRECTORY_OFFSET,
                   TEST_TOTAL_BYTES - TEST_DIRECTORY_OFFSET));
    assert(!stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture)));

    make_fixture();
    fixture[TEST_PAYLOAD_OFFSET + 12u] = 0x41u;
    write_u32_be(fixture + 24u,
        crc32_test(fixture + TEST_DIRECTORY_OFFSET,
                   TEST_TOTAL_BYTES - TEST_DIRECTORY_OFFSET));
    assert(!stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture)));

    make_fixture();
    write_u32_be(fixture + 16u, TEST_PAYLOAD_OFFSET + 1u);
    write_u32_be(fixture + 24u,
        crc32_test(fixture + TEST_DIRECTORY_OFFSET,
                   TEST_TOTAL_BYTES - TEST_DIRECTORY_OFFSET));
    assert(!stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture)));

    make_fixture();
    assert(!stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture) - 1u));
    assert(!stronghold_locale_catalog_open(&catalog, NULL, sizeof(fixture)));
    assert(!stronghold_locale_catalog_open(&catalog, fixture, sizeof(fixture), NULL));
}

int main(void)
{
    test_valid_lookup();
    test_rejects_corruption();
    puts("PASS: SHLC directory, CRC32, strict UTF-8, bounds, sort and key lookup");
    return 0;
}
