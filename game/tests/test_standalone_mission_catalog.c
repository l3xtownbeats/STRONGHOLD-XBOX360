#include "standalone_mission_catalog.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_catalog_entries(void)
{
    assert(stronghold_standalone_mission_count() == 25u);
    const char *const first_ascii = "8 Player Mayhem.map";
    const char *const last_ascii = "The Emerging City.map";
    for (uint32_t index = 0u; index < stronghold_standalone_mission_count(); ++index) {
        StrongholdStandaloneMissionInfo info;
        assert(stronghold_standalone_mission_get_info(index, &info));
        assert(info.title_record == index + 1u);
        assert(info.map_filename != NULL && info.map_filename[0] != '\0');
        assert(info.expected_sha256 != NULL && strlen(info.expected_sha256) == 64u);
        assert(info.expected_map_side == 160u || info.expected_map_side == 200u ||
               info.expected_map_side == 300u || info.expected_map_side == 400u);
        for (const unsigned char *p = (const unsigned char *)info.map_filename; *p; ++p)
            assert(*p < 0x80u);
        for (uint32_t previous = 0u; previous < index; ++previous) {
            StrongholdStandaloneMissionInfo other;
            assert(stronghold_standalone_mission_get_info(previous, &other));
            assert(strcmp(info.map_filename, other.map_filename) != 0);
        }
    }

    StrongholdStandaloneMissionInfo info;
    assert(stronghold_standalone_mission_get_info(0u, &info));
    assert(strcmp(info.map_filename, first_ascii) == 0);
    assert(stronghold_standalone_mission_get_info(24u, &info));
    assert(strcmp(info.map_filename, last_ascii) == 0);
    assert(!stronghold_standalone_mission_get_info(25u, &info));
    assert(!stronghold_standalone_mission_get_info(0u, NULL));
}

static void test_title_requires_localization(void)
{
    char output[128];
    size_t written = 123u;
    assert(!stronghold_standalone_mission_get_title_utf8(
        NULL, 0u, output, sizeof(output), &written));
    assert(written == 0u);
    assert(output[0] == '\0');
}

int main(void)
{
    test_catalog_entries();
    test_title_requires_localization();
    puts("PASS: standalone mission catalog");
    return 0;
}
