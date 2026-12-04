#include "dialog_text.h"

#include "tex_sections.h"

typedef struct {
    uint16_t section;
    uint32_t index;
} StrongholdDialogTextKey;

static const StrongholdDialogTextKey DIALOG_TEXT_KEYS[
    STRONGHOLD_DIALOG_TEXT_COUNT
] = {
    [STRONGHOLD_DIALOG_TEXT_QUIT_TITLE] = {
        STRONGHOLD_TEX_MAIN_MENU, 5u
    },
    [STRONGHOLD_DIALOG_TEXT_QUIT_YES] = {
        STRONGHOLD_TEX_GAME_OPTIONS, 22u
    },
    [STRONGHOLD_DIALOG_TEXT_QUIT_NO] = {
        STRONGHOLD_TEX_GAME_OPTIONS, 23u
    },
    [STRONGHOLD_DIALOG_TEXT_LOAD_TITLE] = {
        STRONGHOLD_TEX_GAME_OPTIONS, 2u
    },
    [STRONGHOLD_DIALOG_TEXT_LOAD_SAVE_COLUMN] = {
        STRONGHOLD_TEX_GAME_OPTIONS, 27u
    },
    [STRONGHOLD_DIALOG_TEXT_LOAD_DATE_COLUMN] = {
        STRONGHOLD_TEX_GAME_OPTIONS, 28u
    },
    [STRONGHOLD_DIALOG_TEXT_COMBAT_CAMPAIGN_TITLE] = {
        STRONGHOLD_TEX_MAIN_MENU, 15u
    }
};

bool stronghold_dialog_text_get_utf8(
    const StrongholdLocaleRuntime *locale,
    StrongholdDialogTextId id,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (output != NULL && output_capacity != 0u)
        output[0] = '\0';
    if ((unsigned)id >= (unsigned)STRONGHOLD_DIALOG_TEXT_COUNT)
        return false;

    const StrongholdDialogTextKey key = DIALOG_TEXT_KEYS[(unsigned)id];
    return stronghold_locale_get_utf8(
        locale, key.section, key.index,
        output, output_capacity, written_bytes);
}

bool stronghold_military_mission_name_get_utf8(
    const StrongholdLocaleRuntime *locale,
    uint32_t mission_number,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (mission_number == 0u || mission_number > 21u) {
        if (written_bytes != NULL)
            *written_bytes = 0u;
        if (output != NULL && output_capacity != 0u)
            output[0] = '\0';
        return false;
    }

    return stronghold_locale_get_utf8(
        locale, STRONGHOLD_TEX_MISSION_NAMES, mission_number,
        output, output_capacity, written_bytes);
}

bool stronghold_economic_mission_name_get_utf8(
    const StrongholdLocaleRuntime *locale,
    uint32_t mission_number,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (mission_number == 0u || mission_number > 5u) {
        if (written_bytes != NULL)
            *written_bytes = 0u;
        if (output != NULL && output_capacity != 0u)
            output[0] = '\0';
        return false;
    }

    /* Five economic campaign titles follow the 21 military titles in section 197. */
    return stronghold_locale_get_utf8(
        locale, STRONGHOLD_TEX_MISSION_NAMES, 21u + mission_number,
        output, output_capacity, written_bytes);
}
