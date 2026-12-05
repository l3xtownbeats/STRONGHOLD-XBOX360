#ifndef STRONGHOLD_CAMPAIGN_TEXT_H
#define STRONGHOLD_CAMPAIGN_TEXT_H

#include "locale_runtime.h"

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
 * Resolves sourcehold/Sourcehold TextSection ordinals for Stronghold 2001.
 * Military mission numbers are 1..21; economic mission numbers are 1..5.
 * An absent narrative/objective section is reported as false, not guessed.
 */
bool stronghold_campaign_text_resolve_section(
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind,
    uint16_t *section);

uint32_t stronghold_campaign_text_count(
    const StrongholdLocaleRuntime *locale,
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind);

bool stronghold_campaign_text_get_utf8(
    const StrongholdLocaleRuntime *locale,
    StrongholdCampaignKind campaign,
    uint32_t mission_number,
    StrongholdCampaignTextKind text_kind,
    uint32_t text_index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

#endif
