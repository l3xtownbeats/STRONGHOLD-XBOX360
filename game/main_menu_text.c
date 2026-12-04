#include "main_menu_text.h"

#include <stddef.h>

typedef struct {
    uint16_t section;
    uint32_t index;
} StrongholdMainMenuTextKey;

static const StrongholdMainMenuButtonLayout MAIN_MENU_BUTTON_LAYOUTS[
    STRONGHOLD_MAIN_MENU_ITEM_COUNT
] = {
    [STRONGHOLD_MAIN_MENU_EXIT] = {
        123u, 515u, STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END, 68u, 0u, 0u, false
    },
    [STRONGHOLD_MAIN_MENU_CREDITS] = {
        433u, 594u, STRONGHOLD_MAIN_MENU_ATLAS_INTERFACE_BUTTONS, 77u, 0u, 0u, false
    },
    [STRONGHOLD_MAIN_MENU_TUTORIAL] = {
        708u, 528u, STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END, 72u, 0u, 0u, false
    },
    [STRONGHOLD_MAIN_MENU_COMBAT] = {
        186u, 212u, STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END, 15u, 1u, 0u, true
    },
    [STRONGHOLD_MAIN_MENU_ECONOMY] = {
        345u, 212u, STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END, 32u, 18u, 1u, true
    },
    [STRONGHOLD_MAIN_MENU_MAP_EDITOR] = {
        504u, 212u, STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END, 49u, 35u, 2u, true
    },
    [STRONGHOLD_MAIN_MENU_LOAD_GAME] = {
        663u, 212u, STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END, 66u, 52u, 3u, true
    },
    [STRONGHOLD_MAIN_MENU_SETTINGS] = {
        750u, 415u, STRONGHOLD_MAIN_MENU_ATLAS_INTERFACE_BUTTONS, 88u, 0u, 0u, false
    }
};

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

bool stronghold_main_menu_button_layout(
    StrongholdMainMenuItem item,
    StrongholdMainMenuButtonLayout *layout)
{
    if ((unsigned)item >= (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT ||
        layout == NULL)
        return false;
    *layout = MAIN_MENU_BUTTON_LAYOUTS[(unsigned)item];
    return true;
}

StrongholdMainMenuItem stronghold_main_menu_focus_step(
    StrongholdMainMenuItem current,
    int32_t direction)
{
    if ((unsigned)current >= (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT ||
        (direction != 1 && direction != -1))
        return STRONGHOLD_MAIN_MENU_EXIT;

    if (direction > 0) {
        return (StrongholdMainMenuItem)(
            ((unsigned)current + 1u) %
            (unsigned)STRONGHOLD_MAIN_MENU_ITEM_COUNT);
    }

    return current == STRONGHOLD_MAIN_MENU_EXIT
        ? (StrongholdMainMenuItem)(STRONGHOLD_MAIN_MENU_ITEM_COUNT - 1)
        : (StrongholdMainMenuItem)(current - 1);
}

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
