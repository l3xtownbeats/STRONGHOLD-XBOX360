#ifndef STRONGHOLD_CAMPAIGN_TEXT_H
#define STRONGHOLD_CAMPAIGN_TEXT_H

#include "localization.h"

typedef enum {
    STRONGHOLD_CAMPAIGN_MILITARY = 0,
    STRONGHOLD_CAMPAIGN_ECONOMIC = 1
} StrongholdCampaignKind;

typedef enum {
    STRONGHOLD_CAMPAIGN_TEXT_NARRATIVE = 0,
    STRONGHOLD_CAMPAIGN_TEXT_BRIEF = 1,
    STRONGHOLD_CAMPAIGN_TEXT_OBJECTIVES = 2,
    STRONGHOLD_CAMPAIGN_TEXT_HINTS = 3
} StrongholdCampaignTextKind;

/*
 * Resolve the Sourcehold TextSection mapping for Stronghold 2001.
 * Military missions are numbered 1..21; economic missions are 1..5.
 * Missing source sections return false rather than inventing a key.
 */
bool stronghold_campaign_text_resolve_section(
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind,
    uint16_t *section);

uint32_t stronghold_campaign_text_count(
    const StrongholdLocalization *localization,
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind);

/*
 * text_index is the zero-based physical record index within the resolved
 * section. Economic briefs share section 196: mission N is record N (1..5);
 * record 0 is the common section heading.
 */
bool stronghold_campaign_text_get_utf8(
    const StrongholdLocalization *localization,
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind,
    uint32_t text_index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

/*
 * Return the first populated Russian record in a campaign section.
 * On a long entry the output is a complete-codepoint UTF-8 prefix;
 * truncated is set so the caller can add a visual ellipsis.
 */
bool stronghold_campaign_text_get_preview_utf8(
    const StrongholdLocalization *localization,
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind,
    char *output,
    size_t output_capacity,
    uint32_t *record_index,
    bool *truncated);

#endif
