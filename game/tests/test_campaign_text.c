#include "campaign_text.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    uint16_t narrative;
    uint16_t brief;
    uint16_t objectives;
    uint16_t hints;
} ExpectedMilitary;

static const ExpectedMilitary expected_military[21] = {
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

static uint16_t expected_kind(const ExpectedMilitary *mission,
                             StrongholdCampaignTextKind kind)
{
    switch (kind) {
    case STRONGHOLD_CAMPAIGN_TEXT_NARRATIVE:
        return mission->narrative;
    case STRONGHOLD_CAMPAIGN_TEXT_BRIEF:
        return mission->brief;
    case STRONGHOLD_CAMPAIGN_TEXT_OBJECTIVES:
        return mission->objectives;
    case STRONGHOLD_CAMPAIGN_TEXT_HINTS:
        return mission->hints;
    default:
        return UINT16_MAX;
    }
}

static void test_all_military_mission_sections(void)
{
    for (uint32_t mission = 1u; mission <= 21u; ++mission) {
        for (uint32_t kind = STRONGHOLD_CAMPAIGN_TEXT_NARRATIVE;
             kind <= STRONGHOLD_CAMPAIGN_TEXT_HINTS; ++kind) {
            const uint16_t expected = expected_kind(
                &expected_military[mission - 1u],
                (StrongholdCampaignTextKind)kind);
            uint16_t actual = 0u;
            const bool resolved = stronghold_campaign_text_resolve_section(
                STRONGHOLD_CAMPAIGN_MILITARY, mission,
                (StrongholdCampaignTextKind)kind, &actual);
            if (expected == UINT16_MAX) {
                assert(!resolved);
                assert(actual == UINT16_MAX);
            } else {
                assert(resolved);
                assert(actual == expected);
            }
        }
    }
}

static void test_all_economic_mission_sections(void)
{
    static const uint16_t expected_hints[5] = { 191u, 192u, 193u, 194u, 195u };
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

static void test_invalid_keys_and_locale_counts(void)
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

    StrongholdLocaleRuntime locale = {0};
    locale.open = true;
    locale.tex.sections[100].record_count = 3u;
    locale.tex.sections[101].record_count = 2u;
    locale.tex.sections[196].record_count = 4u;
    assert(stronghold_campaign_text_count(
        &locale, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF) == 3u);
    assert(stronghold_campaign_text_count(
        &locale, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_OBJECTIVES) == 2u);
    assert(stronghold_campaign_text_count(
        &locale, STRONGHOLD_CAMPAIGN_ECONOMIC, 5u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF) == 4u);
    assert(stronghold_campaign_text_count(
        &locale, STRONGHOLD_CAMPAIGN_MILITARY, 22u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF) == 0u);
    assert(stronghold_campaign_text_count(
        NULL, STRONGHOLD_CAMPAIGN_MILITARY, 1u,
        STRONGHOLD_CAMPAIGN_TEXT_BRIEF) == 0u);
}

int main(void)
{
    test_all_military_mission_sections();
    test_all_economic_mission_sections();
    test_invalid_keys_and_locale_counts();
    puts("PASS: 21 military + 5 economic campaign text section mappings");
    return 0;
}
