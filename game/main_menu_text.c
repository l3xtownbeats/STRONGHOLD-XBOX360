#include "main_menu_text.h"

#include <stddef.h>

typedef struct {
    uint16_t section;
    uint32_t index;
} StrongholdMainMenuTextKey;

static const StrongholdMainMenuTextKey MAIN_MENU_TEXT_KEYS[
    STRONGHOLD_MAIN_MENU_ITEM_COUNT
] = {
    [STRONGHOLD_MAIN_MENU_EXIT] = { 5u, 5u },
    [STRONGHOLD_MAIN_MENU_CREDITS] = { 8u, 301u },
    [STRONGHOLD_MAIN_MENU_TUTORIAL] = { 8u, 286u },
    [STRONGHOLD_MAIN_MENU_COMBAT] = { 8u, 226u },
    [STRONGHOLD_MAIN_MENU_ECONOMY] = { 8u, 227u },
    [STRONGHOLD_MAIN_MENU_MAP_EDITOR] = { 8u, 228u },
    [STRONGHOLD_MAIN_MENU_LOAD_GAME] = { 8u, 229u },
    [STRONGHOLD_MAIN_MENU_SETTINGS] = { 74u, 24u }
};

bool stronghold_main_menu_text_key(
    StrongholdMainMenuItem item,
    uint16_t *section,
    uint32_t *index)
{
    if ((unsigned)item >= (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT ||
        section == NULL || index == NULL)
        return false;

    *section = MAIN_MENU_TEXT_KEYS[(unsigned)item].section;
    *index = MAIN_MENU_TEXT_KEYS[(unsigned)item].index;
    return true;
}

bool stronghold_main_menu_text_get_utf8(
    const StrongholdLocalization *localization,
    StrongholdMainMenuItem item,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (output != NULL && output_capacity != 0u)
        output[0] = '\0';

    uint16_t section = 0u;
    uint32_t index = 0u;
    if (localization == NULL || !localization->has_tex ||
        !stronghold_main_menu_text_key(item, &section, &index))
        return false;

    return stronghold_localization_get_tex_utf8(
        localization, section, index, output, output_capacity, written_bytes);
}
