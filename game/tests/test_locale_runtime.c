#include "locale_runtime.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    TEST_TEX_BYTES = STRONGHOLD_TEX_HEADER_BYTES + 17 * 2
};

static void put_u16(uint8_t *bytes, size_t offset, uint16_t value)
{
    bytes[offset] = (uint8_t)value;
    bytes[offset + 1u] = (uint8_t)(value >> 8);
}

static void put_u32(uint8_t *bytes, size_t offset, uint32_t value)
{
    put_u16(bytes, offset, (uint16_t)value);
    put_u16(bytes, offset + 2u, (uint16_t)(value >> 16));
}

static uint8_t *make_russian_main_menu(void)
{
    uint8_t *bytes = (uint8_t *)calloc(1u, TEST_TEX_BYTES);
    if (bytes == NULL)
        return NULL;
    for (uint32_t index = 0u; index < STRONGHOLD_TEX_OFFSET_COUNT; ++index)
        put_u32(bytes, (size_t)index * 4u, index < 6u ? 0u : 17u);

    /* Five empty menu strings, then Main Menu record 5 = ЖЯ. */
    size_t cursor = STRONGHOLD_TEX_HEADER_BYTES;
    for (uint32_t index = 0u; index < 5u; ++index) {
        put_u16(bytes, cursor, 0u);
        put_u16(bytes, cursor + 2u, 0u);
        cursor += 4u;
    }
    put_u16(bytes, cursor, 0x0416u);
    put_u16(bytes, cursor + 2u, 0x042Fu);
    put_u16(bytes, cursor + 4u, 0u);
    put_u16(bytes, cursor + 6u, 0u);
    return bytes;
}

static void test_owned_runtime_index_and_zero_allocation_lookup(void)
{
    uint8_t *bytes = make_russian_main_menu();
    assert(bytes != NULL);
    StrongholdLocaleRuntime runtime = {0};
    assert(stronghold_locale_open_owned(&runtime, bytes, TEST_TEX_BYTES));
    assert(runtime.open && runtime.owned_bytes == bytes);
    assert(stronghold_locale_record_count(&runtime) == 6u);
    assert(stronghold_locale_cyrillic_record_count(&runtime) == 1u);
    assert(stronghold_locale_empty_record_count(&runtime) == 5u);
    assert(stronghold_locale_section_record_count(
        &runtime, STRONGHOLD_TEX_MAIN_MENU) == 6u);
    assert(stronghold_locale_has_cyrillic(
        &runtime, STRONGHOLD_TEX_MAIN_MENU, 5u));
    assert(!stronghold_locale_has_cyrillic(
        &runtime, STRONGHOLD_TEX_MAIN_MENU, 0u));

    char output[16];
    size_t written = 0u;
    assert(stronghold_locale_get_utf8(
        &runtime, STRONGHOLD_TEX_MAIN_MENU, 5u,
        output, sizeof(output), &written));
    assert(strcmp(output, "ЖЯ") == 0 && written == 4u);
    assert(!stronghold_locale_get_utf8(
        &runtime, STRONGHOLD_TEX_MAIN_MENU, 6u,
        output, sizeof(output), &written));

    stronghold_locale_close(&runtime);
    assert(!runtime.open && runtime.owned_bytes == NULL);
    assert(stronghold_locale_record_count(&runtime) == 0u);
}

static void test_failed_open_does_not_take_byte_ownership(void)
{
    uint8_t *bytes = (uint8_t *)calloc(1u, 12u);
    assert(bytes != NULL);
    StrongholdLocaleRuntime runtime = {0};
    assert(!stronghold_locale_open_owned(&runtime, bytes, 12u));
    assert(runtime.owned_bytes == NULL && !runtime.open);
    free(bytes);
}

int main(void)
{
    test_owned_runtime_index_and_zero_allocation_lookup();
    test_failed_open_does_not_take_byte_ownership();
    puts("PASS: persistent locale index, UTF-8 lookup, Cyrillic and ownership");
    return 0;
}
