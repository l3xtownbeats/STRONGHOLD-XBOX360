#include "campaign_text.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint16_t expected_military[21][4] = {
    { UINT16_MAX, 100u, 101u, 102u },
    { 103u, 104u, 105u, 106u },
    { 107u, 108u, 109u, 110u },
    { 111u, 112u, 113u, 114u },
    { 115u, 116u, 117u, 118u },
    { UINT16_MAX, 120u, 121u, 122u },
    { 123u, 124u, 125u, 126u },
    { 127u, 128u, 129u, 130u },
    { 131u, 132u, 133u, 134u },
    { 135u, 136u, 137u, 138u },
    { 139u, 140u, 141u, 142u },
    { UINT16_MAX, 144u, 145u, 146u },
    { 147u, 148u, 149u, 150u },
    { 151u, 152u, 153u, 154u },
    { 155u, 156u, 157u, 158u },
    { UINT16_MAX, 160u, 161u, 162u },
    { 163u, 164u, 165u, 166u },
    { 167u, 168u, 169u, 170u },
    { 171u, 172u, 173u, 174u },
    { 175u, 176u, 177u, 178u },
    { 179u, 180u, 181u, 182u }
};

static uint16_t expected_kind(const uint16_t mission[4],
                             StrongholdCampaignTextKind kind)
{
    if (kind > STRONGHOLD_CAMPAIGN_TEXT_HINTS)
        return UINT16_MAX;
    return mission[(unsigned)kind];
}

static void test_all_military_sections(void)
{
    for (uint32_t mission = 1u; mission <= 21u; ++mission) {
        for (uint32_t kind = 0u; kind <= 3u; ++kind) {
            uint16_t section = 0u;
            const uint16_t expected = expected_kind(
                expected_military[mission - 1u], (StrongholdCampaignTextKind)kind);
            const bool resolved = stronghold_campaign_text_resolve_section(
                STRONGHOLD_CAMPAIGN_MILITARY, mission,
                (StrongholdCampaignTextKind)kind, &section);
            assert(resolved == (expected != UINT16_MAX));
            assert(section == expected);
        }
    }
}

static void test_economic_sections(void)
{
    const uint16_t expected_hints[5] = { 191u, 192u, 193u, 194u, 195u };
    for (uint32_t mission = 1u; mission <= 5u; ++mission) {
        uint16_t section = 0u;
        assert(stronghold_campaign_text_resolve_section(
            STRONGHOLD_CAMPAIGN_ECONOMIC, mission,
            STRONGHOLD_CAMPAIGN_TEXT_BRIEF, &section));
        assert(section == 196u);
        assert(stronghold_campaign_text_resolve_section(
            STRONGHOLD_CAMPAIGN_ECONOMIC, mission,
            STRONGHOLD_CAMPAIGN_TEXT_HINTS, &section));
        assert(section == expected_hints[mission - 1u]);
        assert(!stronghold_campaign_text_resolve_section(
            STRONGHOLD_CAMPAIGN_ECONOMIC, mission,
            STRONGHOLD_CAMPAIGN_TEXT_OBJECTIVES, &section));
    }
}

static void test_invalid_and_unsupported_sections(void)
{
    uint16_t section = 0u;
    assert(!stronghold_campaign_text_resolve_section(
        STRONGHOLD_CAMPAIGN_MILITARY, 0u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF, &section));
    assert(!stronghold_campaign_text_resolve_section(
        STRONGHOLD_CAMPAIGN_MILITARY, 22u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF, &section));
    assert(!stronghold_campaign_text_resolve_section(
        STRONGHOLD_CAMPAIGN_ECONOMIC, 6u,
        STRONGHOLD_CAMPAIGN_TEXT_HINTS, &section));
    assert(!stronghold_campaign_text_resolve_section(
        STRONGHOLD_CAMPAIGN_ECONOMIC, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_NARRATIVE, &section));
    assert(!stronghold_campaign_text_resolve_section(
        STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        (StrongholdCampaignTextKind)99, &section));
    assert(!stronghold_campaign_text_resolve_section(
        STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF, NULL));

    StrongholdLocalization localization = {0};
    localization.has_tex = true;
    localization.tex.sections[100].record_count = 3u;
    localization.tex.sections[101].record_count = 2u;
    localization.tex.sections[196].record_count = 4u;
    assert(stronghold_campaign_text_count(
        &localization, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF) == 3u);
    assert(stronghold_campaign_text_count(
        &localization, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_OBJECTIVES) == 2u);
    assert(stronghold_campaign_text_count(
        &localization, STRONGHOLD_CAMPAIGN_ECONOMIC, 5u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF) == 4u);
    assert(stronghold_campaign_text_count(
        &localization, STRONGHOLD_CAMPAIGN_MILITARY, 22u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF) == 0u);
    assert(stronghold_campaign_text_count(
        NULL, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF) == 0u);
}

enum {
    CAMPAIGN_FIXTURE_SECTION_BYTES = 128u,
    CAMPAIGN_FIXTURE_BYTES = STRONGHOLD_TEX_HEADER_BYTES +
        STRONGHOLD_TEX_FILE_SECTION_COUNT * CAMPAIGN_FIXTURE_SECTION_BYTES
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

static uint8_t *make_campaign_fixture(void)
{
    uint8_t *bytes = (uint8_t *)calloc(1u, CAMPAIGN_FIXTURE_BYTES);
    if (bytes == NULL)
        return NULL;

    const uint32_t units_per_section =
        CAMPAIGN_FIXTURE_SECTION_BYTES / 2u;
    for (uint32_t i = 0u; i < STRONGHOLD_TEX_OFFSET_COUNT; ++i)
        put_u32_le(bytes + (size_t)i * 4u, i * units_per_section);

    for (uint16_t section = 0u;
         section < STRONGHOLD_TEX_FILE_SECTION_COUNT;
         ++section) {
        const size_t start = STRONGHOLD_TEX_HEADER_BYTES +
            (size_t)section * CAMPAIGN_FIXTURE_SECTION_BYTES;
        put_u16_le(bytes + start + 0u, (uint16_t)'A');
        put_u16_le(bytes + start + 2u, (uint16_t)'B');
        put_u16_le(bytes + start + 4u, 0u);
        put_u16_le(bytes + start + 6u, 0u);
    }

    /* Mission 1 brief section 100 has a parenthesized caption before content. */
    static const uint16_t caption[] = {
        (uint16_t)'(', 0x0421u, 0x0432u, 0x0435u, 0x0434u,
        0x0435u, 0x043D, 0x0438u, 0x044Fu, (uint16_t)')'
    };
    static const uint16_t brief[] = {
        0x0411u, 0x0440u, 0x0438u, 0x0444u,
        0x0438u, 0x043Du, 0x0433u
    };
    const size_t brief_start = STRONGHOLD_TEX_HEADER_BYTES +
        (size_t)STRONGHOLD_TEX_MISSION_ONE_BRIEF *
        CAMPAIGN_FIXTURE_SECTION_BYTES;
    for (size_t i = 0u; i < sizeof(caption) / sizeof(caption[0]); ++i)
        put_u16_le(bytes + brief_start + i * 2u, caption[i]);
    size_t second_record = brief_start + sizeof(caption) + 4u;
    put_u16_le(bytes + brief_start + sizeof(caption), 0u);
    put_u16_le(bytes + brief_start + sizeof(caption) + 2u, 0u);
    for (size_t i = 0u; i < sizeof(brief) / sizeof(brief[0]); ++i)
        put_u16_le(bytes + second_record + i * 2u, brief[i]);
    put_u16_le(bytes + second_record + sizeof(brief), 0u);
    put_u16_le(bytes + second_record + sizeof(brief) + 2u, 0u);

    /* Mission 1 objective section 101 contains only its caption. */
    static const uint16_t objective_caption[] = {
        (uint16_t)'(', 0x0426u, 0x0435u, 0x043Bu, 0x0438u, (uint16_t)')'
    };
    const size_t objective_start = STRONGHOLD_TEX_HEADER_BYTES +
        (size_t)STRONGHOLD_TEX_MISSION_ONE_OBJECTIVES *
        CAMPAIGN_FIXTURE_SECTION_BYTES;
    for (size_t i = 0u; i < sizeof(objective_caption) / sizeof(objective_caption[0]); ++i)
        put_u16_le(bytes + objective_start + i * 2u, objective_caption[i]);
    put_u16_le(bytes + objective_start + sizeof(objective_caption), 0u);
    put_u16_le(bytes + objective_start + sizeof(objective_caption) + 2u, 0u);

    /*
     * Economic mission briefs share section 196:
     * record 0 is the heading; records 1..5 are missions 1..5.
     */
    const size_t economic_start = STRONGHOLD_TEX_HEADER_BYTES +
        (size_t)STRONGHOLD_TEX_ECO_MISSION_BRIEF *
        CAMPAIGN_FIXTURE_SECTION_BYTES;
    static const uint16_t economic_heading[] = {
        0x0421u, 0x0432u, 0x043Eu, 0x0434u, 0x043Au, 0x0430u
    };
    for (size_t i = 0u; i < sizeof(economic_heading) / sizeof(economic_heading[0]); ++i)
        put_u16_le(bytes + economic_start + i * 2u, economic_heading[i]);
    size_t economic_cursor = economic_start + sizeof(economic_heading) + 4u;
    for (uint16_t mission = 1u; mission <= 5u; ++mission) {
        put_u16_le(bytes + economic_cursor, 0x042Du); /* Э */
        put_u16_le(bytes + economic_cursor + 2u, (uint16_t)('0' + mission));
        put_u16_le(bytes + economic_cursor + 4u, 0u);
        put_u16_le(bytes + economic_cursor + 6u, 0u);
        economic_cursor += 8u;
    }
    return bytes;
}

static void test_campaign_text_lookup_and_safe_preview(void)
{
    uint8_t *bytes = make_campaign_fixture();
    assert(bytes != NULL);
    StrongholdLocalization localization = {0};
    assert(stronghold_localization_open(
        bytes, CAMPAIGN_FIXTURE_BYTES, NULL, 0u,
        &localization) == STRONGHOLD_LOCALIZATION_OK);

    assert(stronghold_campaign_text_count(
        &localization, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF) > 0u);

    char full[32];
    size_t written = 0u;
    assert(stronghold_campaign_text_get_utf8(
        &localization, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF, 1u,
        full, sizeof(full), &written));
    assert(strcmp(full, "Брифинг") == 0 && written == 14u);

    char preview[8] = {0};
    uint32_t record_index = UINT32_MAX;
    bool truncated = false;
    assert(stronghold_campaign_text_get_preview_utf8(
        &localization, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF,
        preview, sizeof(preview), &record_index, &truncated));
    assert(strcmp(preview, "Бри") == 0);
    assert(record_index == 1u && truncated);

    char objective_preview[32] = {0};
    assert(!stronghold_campaign_text_get_preview_utf8(
        &localization, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_OBJECTIVES,
        objective_preview, sizeof(objective_preview), NULL, NULL));
    assert(objective_preview[0] == '\0');

    /* Mission 5 must select physical MLB/TEX record 5, not shared record 1. */
    char economic_brief[32] = {0};
    record_index = UINT32_MAX;
    truncated = false;
    assert(stronghold_campaign_text_get_preview_utf8(
        &localization, STRONGHOLD_CAMPAIGN_ECONOMIC, 5u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF,
        economic_brief, sizeof(economic_brief), &record_index, &truncated));
    assert(strcmp(economic_brief, "Э5") == 0);
    assert(record_index == 5u && !truncated);

    stronghold_localization_close(&localization);
    free(bytes);
}

int main(void)
{
    test_all_military_sections();
    test_economic_sections();
    test_invalid_and_unsupported_sections();
    test_campaign_text_lookup_and_safe_preview();
    puts("PASS: 21 military + 5 economic campaign mappings and mission-specific previews");
    return 0;
}
