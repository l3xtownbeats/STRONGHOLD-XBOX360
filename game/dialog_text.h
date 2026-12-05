#ifndef STRONGHOLD_DIALOG_TEXT_H
#define STRONGHOLD_DIALOG_TEXT_H

#include "locale_runtime.h"

typedef enum {
    STRONGHOLD_DIALOG_TEXT_QUIT_TITLE = 0,
    STRONGHOLD_DIALOG_TEXT_QUIT_YES,
    STRONGHOLD_DIALOG_TEXT_QUIT_NO,
    STRONGHOLD_DIALOG_TEXT_LOAD_TITLE,
    STRONGHOLD_DIALOG_TEXT_LOAD_SAVE_COLUMN,
    STRONGHOLD_DIALOG_TEXT_LOAD_DATE_COLUMN,
    STRONGHOLD_DIALOG_TEXT_COMBAT_CAMPAIGN_TITLE,
    STRONGHOLD_DIALOG_TEXT_COUNT
} StrongholdDialogTextId;

/*
 * Semantic bindings mirrored from Sourcehold's MIT-licensed MenuUtils.cpp:
 * QuitDialog, LoadDialog and CombatMenuDialog. Only source key metadata is
 * retained; actual strings come from the user's mounted sh.tex.
 */
bool stronghold_dialog_text_get_utf8(
    const StrongholdLocaleRuntime *locale,
    StrongholdDialogTextId id,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

/*
 * CombatMenuDialog builds 21 rows from T_MISSION_NAMES indices 1..21.
 * Mission numbers are 1-based; zero and values above 21 are rejected.
 */
bool stronghold_military_mission_name_get_utf8(
    const StrongholdLocaleRuntime *locale,
    uint32_t mission_number,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

/*
 * The selected HD text source also has five economic-campaign titles at
 * T_MISSION_NAMES indices 22..26. Economic mission numbers are 1-based.
 */
bool stronghold_economic_mission_name_get_utf8(
    const StrongholdLocaleRuntime *locale,
    uint32_t mission_number,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

#endif
