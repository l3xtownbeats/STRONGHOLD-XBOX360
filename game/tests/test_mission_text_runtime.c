#include "mission_text_runtime.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MISSION_TEXT_UNITS = 10,
    MISSION_FILE_BYTES = 2 + STRONGHOLD_MLB_RECORD_HEADER_BYTES +
                         MISSION_TEXT_UNITS * 2
};

static void put_u16_le(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

static void put_u32_le(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
}

static uint8_t *make_mlb(void)
{
    static const uint16_t phrase[MISSION_TEXT_UNITS] = {
        0x041Fu, 0x0440u, 0x0438u, 0x0432u, 0x0435u,
        0x0442u, 0x0020u, 0x043Cu, 0x0438u, 0x0440u
    };
    uint8_t *bytes = (uint8_t *)calloc(1u, MISSION_FILE_BYTES);
    if (bytes == NULL)
        return NULL;
    put_u16_le(bytes, 1u);
    put_u32_le(bytes + 2u + 14u, MISSION_TEXT_UNITS);
    for (size_t i = 0u; i < MISSION_TEXT_UNITS; ++i)
        put_u16_le(bytes + 2u + STRONGHOLD_MLB_RECORD_HEADER_BYTES + i * 2u,
                   phrase[i]);
    return bytes;
}

static void test_persistent_mission_text_lookup(void)
{
    uint8_t *bytes = make_mlb();
    assert(bytes != NULL);
    StrongholdMissionTextRuntime runtime = {0};
    assert(stronghold_mission_text_open_owned(&runtime, bytes, MISSION_FILE_BYTES));
    assert(runtime.open && runtime.owned_bytes == bytes);
    assert(stronghold_mission_text_record_count(&runtime) == 1u);
    assert(stronghold_mission_text_cyrillic_record_count(&runtime) == 1u);
    assert(stronghold_mission_text_empty_record_count(&runtime) == 0u);
    assert(stronghold_mission_text_has_cyrillic(&runtime, 0u));
    uint32_t first_nonempty = UINT32_MAX;
    assert(stronghold_mission_text_first_nonempty_record(&runtime, &first_nonempty));
    assert(first_nonempty == 0u);

    char output[64];
    size_t written = 0u;
    assert(stronghold_mission_text_get_utf8(
        &runtime, 0u, output, sizeof(output), &written));
    assert(strcmp(output, "Привет мир") == 0);
    assert(written == strlen("Привет мир"));

    char too_small[3] = "xx";
    assert(!stronghold_mission_text_get_utf8(
        &runtime, 0u, too_small, sizeof(too_small), NULL));
    assert(too_small[0] == '\0');

    char missing[8] = "stale";
    assert(!stronghold_mission_text_get_utf8(
        &runtime, 1u, missing, sizeof(missing), NULL));
    assert(missing[0] == '\0');
    assert(!stronghold_mission_text_has_cyrillic(&runtime, 1u));

    stronghold_mission_text_close(&runtime);
    assert(!runtime.open && runtime.owned_bytes == NULL && runtime.records == NULL);
    assert(stronghold_mission_text_record_count(&runtime) == 0u);
}

static void test_failed_open_does_not_take_ownership(void)
{
    uint8_t *bytes = (uint8_t *)calloc(1u, 2u);
    assert(bytes != NULL);
    StrongholdMissionTextRuntime runtime = {0};
    assert(!stronghold_mission_text_open_owned(&runtime, bytes, 2u));
    assert(!runtime.open && runtime.owned_bytes == NULL);
    free(bytes);
    stronghold_mission_text_close(&runtime);
}

int main(void)
{
    test_persistent_mission_text_lookup();
    test_failed_open_does_not_take_ownership();
    puts("PASS: persistent MLB mission text index, UTF-16LE Cyrillic UTF-8 lookup, ownership and bounds");
    return 0;
}
