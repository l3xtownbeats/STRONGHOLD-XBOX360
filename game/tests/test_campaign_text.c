#include "campaign_text.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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

int main(void)
{
    test_all_military_sections();
    test_economic_sections();
    test_invalid_and_unsupported_sections();
    puts("PASS: 21 military + 5 economic campaign text section mappings");
    return 0;
}
