#include "campaign_text.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tex_sections.h"

#define NO_SECTION UINT16_MAX

typedef struct {
    uint16_t narrative;
    uint16_t brief;
    uint16_t objectives;
    uint16_t hints;
} MilitaryMissionSections;

static const MilitaryMissionSections military_missions[21] = {
    { NO_SECTION, STRONGHOLD_TEX_MISSION_ONE_BRIEF,
      STRONGHOLD_TEX_MISSION_ONE_OBJECTIVES, STRONGHOLD_TEX_MISSION_ONE_HINTS },
    { STRONGHOLD_TEX_MISSION_TWO_NARRATIVE, STRONGHOLD_TEX_MISSION_TWO_BRIEF,
      STRONGHOLD_TEX_MISSION_TWO_OBJECTIVES, STRONGHOLD_TEX_MISSION_TWO_HINTS },
    { STRONGHOLD_TEX_MISSION_THREE_NARRATIVE, STRONGHOLD_TEX_MISSION_THREE_BRIEF,
      STRONGHOLD_TEX_MISSION_THREE_OBJECTIVES, STRONGHOLD_TEX_MISSION_THREE_HINTS },
    { STRONGHOLD_TEX_MISSION_FOUR_NARRATIVE, STRONGHOLD_TEX_MISSION_FOUR_BRIEF,
      STRONGHOLD_TEX_MISSION_FOUR_OBJECTIVES, STRONGHOLD_TEX_MISSION_FOUR_HINTS },
    { STRONGHOLD_TEX_MISSION_FIVE_NARRATIVE, STRONGHOLD_TEX_MISSION_FIVE_BRIEF,
      STRONGHOLD_TEX_MISSION_FIVE_OBJECTIVES, STRONGHOLD_TEX_MISSION_FIVE_HINTS },
    { NO_SECTION, STRONGHOLD_TEX_MISSION_SIX_BRIEF,
      STRONGHOLD_TEX_MISSION_SIX_OBJECTIVES, STRONGHOLD_TEX_MISSION_SIX_HINTS },
    { STRONGHOLD_TEX_MISSION_SEVEN_NARRATIVE, STRONGHOLD_TEX_MISSION_SEVEN_BRIEF,
      STRONGHOLD_TEX_MISSION_SEVEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_SEVEN_HINTS },
    { STRONGHOLD_TEX_MISSION_EIGHT_NARRATIVE, STRONGHOLD_TEX_MISSION_EIGHT_BRIEF,
      STRONGHOLD_TEX_MISSION_EIGHT_OBJECTIVES, STRONGHOLD_TEX_MISSION_EIGHT_HINTS },
    { STRONGHOLD_TEX_MISSION_NINE_NARRATIVE, STRONGHOLD_TEX_MISSION_NINE_BRIEF,
      STRONGHOLD_TEX_MISSION_NINE_OBJECTIVES, STRONGHOLD_TEX_MISSION_NINE_HINTS },
    { STRONGHOLD_TEX_MISSION_TEN_NARRATIVE, STRONGHOLD_TEX_MISSION_TEN_BRIEF,
      STRONGHOLD_TEX_MISSION_TEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_TEN_HINTS },
    { STRONGHOLD_TEX_MISSION_ELEVEN_NARRATIVE, STRONGHOLD_TEX_MISSION_ELEVEN_BRIEF,
      STRONGHOLD_TEX_MISSION_ELEVEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_ELEVEN_HINTS },
    { NO_SECTION, STRONGHOLD_TEX_MISSION_TWELVE_BRIEF,
      STRONGHOLD_TEX_MISSION_TWELVE_OBJECTIVES, STRONGHOLD_TEX_MISSION_TWELVE_HINTS },
    { STRONGHOLD_TEX_MISSION_THIRTEEN_NARRATIVE, STRONGHOLD_TEX_MISSION_THIRTEEN_BRIEF,
      STRONGHOLD_TEX_MISSION_THIRTEEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_THIRTEEN_HINTS },
    { STRONGHOLD_TEX_MISSION_FOURTEEN_NARRATIVE, STRONGHOLD_TEX_MISSION_FOURTEEN_BRIEF,
      STRONGHOLD_TEX_MISSION_FOURTEEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_FOURTEEN_HINTS },
    { STRONGHOLD_TEX_MISSION_FIFTEEN_NARRATIVE, STRONGHOLD_TEX_MISSION_FIFTEEN_BRIEF,
      STRONGHOLD_TEX_MISSION_FIFTEEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_FIFTEEN_HINTS },
    { NO_SECTION, STRONGHOLD_TEX_MISSION_SIXTEEN_BRIEF,
      STRONGHOLD_TEX_MISSION_SIXTEEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_SIXTEEN_HINTS },
    { STRONGHOLD_TEX_MISSION_SEVENTEEN_NARRATIVE, STRONGHOLD_TEX_MISSION_SEVENTEEN_BRIEF,
      STRONGHOLD_TEX_MISSION_SEVENTEEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_SEVENTEEN_HINTS },
    { STRONGHOLD_TEX_MISSION_EIGHTEEN_NARRATIVE, STRONGHOLD_TEX_MISSION_EIGHTEEN_BRIEF,
      STRONGHOLD_TEX_MISSION_EIGHTEEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_EIGHTEEN_HINTS },
    { STRONGHOLD_TEX_MISSION_NINETEEN_NARRATIVE, STRONGHOLD_TEX_MISSION_NINETEEN_BRIEF,
      STRONGHOLD_TEX_MISSION_NINETEEN_OBJECTIVES, STRONGHOLD_TEX_MISSION_NINETEEN_HINTS },
    { STRONGHOLD_TEX_MISSION_TWENTY_NARRATIVE, STRONGHOLD_TEX_MISSION_TWENTY_BRIEF,
      STRONGHOLD_TEX_MISSION_TWENTY_OBJECTIVES, STRONGHOLD_TEX_MISSION_TWENTY_HINTS },
    { STRONGHOLD_TEX_MISSION_TWENTY_ONE_NARRATIVE, STRONGHOLD_TEX_MISSION_TWENTY_ONE_BRIEF,
      STRONGHOLD_TEX_MISSION_TWENTY_ONE_OBJECTIVES, STRONGHOLD_TEX_MISSION_TWENTY_ONE_HINTS }
};

static const uint16_t economic_hints[5] = {
    STRONGHOLD_TEX_ECO_MISSION_ONE_HINTS,
    STRONGHOLD_TEX_ECO_MISSION_TWO_HINTS,
    STRONGHOLD_TEX_ECO_MISSION_THREE_HINTS,
    STRONGHOLD_TEX_ECO_MISSION_FOUR_HINTS,
    STRONGHOLD_TEX_ECO_MISSION_FIVE_HINTS
};

static bool localization_has_tex(
    const StrongholdLocalization *localization)
{
    return localization != NULL && localization->has_tex;
}

static bool section_is_available(
    const StrongholdLocalization *localization, uint16_t section)
{
    return localization_has_tex(localization) &&
           section < STRONGHOLD_TEX_FILE_SECTION_COUNT;
}

bool stronghold_campaign_text_resolve_section(
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind,
    uint16_t *section)
{
    if (section == NULL)
        return false;
    *section = NO_SECTION;

    if (campaign == STRONGHOLD_CAMPAIGN_MILITARY) {
        if (mission_number == 0u ||
            mission_number > (uint32_t)(sizeof(military_missions) /
                                        sizeof(military_missions[0])))
            return false;
        const MilitaryMissionSections *const mission =
            &military_missions[mission_number - 1u];
        switch (text_kind) {
        case STRONGHOLD_CAMPAIGN_TEXT_NARRATIVE:
            *section = mission->narrative;
            break;
        case STRONGHOLD_CAMPAIGN_TEXT_BRIEF:
            *section = mission->brief;
            break;
        case STRONGHOLD_CAMPAIGN_TEXT_OBJECTIVES:
            *section = mission->objectives;
            break;
        case STRONGHOLD_CAMPAIGN_TEXT_HINTS:
            *section = mission->hints;
            break;
        default:
            return false;
        }
        return *section != NO_SECTION;
    }

    if (campaign == STRONGHOLD_CAMPAIGN_ECONOMIC) {
        if (mission_number == 0u || mission_number > 5u)
            return false;
        switch (text_kind) {
        case STRONGHOLD_CAMPAIGN_TEXT_BRIEF:
            *section = STRONGHOLD_TEX_ECO_MISSION_BRIEF;
            return true;
        case STRONGHOLD_CAMPAIGN_TEXT_HINTS:
            *section = economic_hints[mission_number - 1u];
            return true;
        default:
            return false;
        }
    }

    return false;
}

uint32_t stronghold_campaign_text_count(
    const StrongholdLocalization *localization,
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind)
{
    uint16_t section = NO_SECTION;
    if (!localization_has_tex(localization) ||
        !stronghold_campaign_text_resolve_section(
            campaign, mission_number, text_kind, &section) ||
        !section_is_available(localization, section))
        return 0u;
    return localization->tex.sections[section].record_count;
}

bool stronghold_campaign_text_get_utf8(
    const StrongholdLocalization *localization,
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind,
    uint32_t text_index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (output != NULL && output_capacity != 0u)
        output[0] = '\0';
    uint16_t section = NO_SECTION;
    if (!localization_has_tex(localization) ||
        !stronghold_campaign_text_resolve_section(
            campaign, mission_number, text_kind, &section) ||
        text_index >= localization->tex.sections[section].record_count)
        return false;
    return stronghold_localization_get_tex_utf8(
        localization, section, text_index, output, output_capacity, written_bytes);
}

bool stronghold_campaign_text_get_preview_utf8(
    const StrongholdLocalization *localization,
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind,
    char *output,
    size_t output_capacity,
    uint32_t *record_index,
    bool *truncated)
{
    if (record_index != NULL)
        *record_index = 0u;
    if (truncated != NULL)
        *truncated = false;
    if (output != NULL && output_capacity != 0u)
        output[0] = '\0';
    if (!localization_has_tex(localization) ||
        output == NULL || output_capacity == 0u)
        return false;

    uint16_t section = NO_SECTION;
    if (!stronghold_campaign_text_resolve_section(
            campaign, mission_number, text_kind, &section))
        return false;
    const uint32_t section_records =
        localization->tex.sections[section].record_count;
    /*
     * The economic campaign stores all five mission briefings in section 196:
     * record 0 is the common heading and records 1..5 belong to missions 1..5.
     * Start directly at the mission's physical record rather than always
     * returning the first mission's briefing.
     */
    const uint32_t start_record =
        campaign == STRONGHOLD_CAMPAIGN_ECONOMIC &&
        text_kind == STRONGHOLD_CAMPAIGN_TEXT_BRIEF
            ? mission_number : 0u;
    uint32_t selected_record = 0u;
    if (!stronghold_localization_find_russian_tex_utf8(
            localization, section, start_record, 1,
            output, output_capacity, &selected_record))
        return false;
    if (campaign == STRONGHOLD_CAMPAIGN_ECONOMIC &&
        text_kind == STRONGHOLD_CAMPAIGN_TEXT_BRIEF &&
        selected_record != mission_number) {
        output[0] = '\0';
        return false;
    }

    /*
     * Other campaign sections commonly begin with a parenthesized caption
     * such as "(Mission 1 briefing)". Do not display that metadata as the
     * mission text. A caption-only section has no content and must not wrap
     * back to the caption after the record search.
     */
    if (!(campaign == STRONGHOLD_CAMPAIGN_ECONOMIC &&
          text_kind == STRONGHOLD_CAMPAIGN_TEXT_BRIEF) &&
        output[0] == '(') {
        if (selected_record + 1u >= section_records) {
            output[0] = '\0';
            return false;
        }
        const uint32_t caption_record = selected_record;
        if (!stronghold_localization_find_russian_tex_utf8(
                localization, section, selected_record + 1u, 1,
                output, output_capacity, &selected_record) ||
            selected_record == caption_record) {
            output[0] = '\0';
            return false;
        }
    }

    const bool complete = stronghold_localization_get_tex_utf8(
        localization, section, selected_record,
        output, output_capacity, NULL);
    if (record_index != NULL)
        *record_index = selected_record;
    if (truncated != NULL)
        *truncated = !complete;
    return complete || output[0] != '\0';
}
