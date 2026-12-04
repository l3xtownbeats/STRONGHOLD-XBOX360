#include "ui_text.h"

static const uint32_t UI_TEXT_KEYS[STRONGHOLD_UI_TEXT_COUNT] = {
    [STRONGHOLD_UI_TEXT_MAIN_MENU] = 0x014F0002u,     /* section 79, index 2 */
    [STRONGHOLD_UI_TEXT_CONTINUE] = 0x01500002u,      /* section 80, index 2 */
    [STRONGHOLD_UI_TEXT_LOAD_GAME] = 0x01500005u,     /* section 80, index 5 */
    [STRONGHOLD_UI_TEXT_SINGLE_PLAYER] = 0x0105000Bu, /* section 5, index 11 */
    [STRONGHOLD_UI_TEXT_MULTIPLAYER] = 0x01050002u,   /* section 5, index 2 */
    [STRONGHOLD_UI_TEXT_SETTINGS] = 0x01050000u,      /* section 5, index 0 */
    [STRONGHOLD_UI_TEXT_EXIT] = 0x0108008Eu,          /* section 8, index 142 */
    [STRONGHOLD_UI_TEXT_BACK] = 0x01050012u,          /* section 5, index 18 */
    [STRONGHOLD_UI_TEXT_START_MISSION] = 0x0105000Du, /* section 5, index 13 */
    [STRONGHOLD_UI_TEXT_END_GAME] = 0x0105000Eu       /* section 5, index 14 */
};

uint32_t stronghold_ui_text_key(StrongholdUiTextId id)
{
    if ((unsigned)id >= (unsigned)STRONGHOLD_UI_TEXT_COUNT)
        return 0u;
    return UI_TEXT_KEYS[(unsigned)id];
}

bool stronghold_ui_text_get(
    const StrongholdLocaleCatalog *catalog,
    StrongholdUiTextId id,
    const char **text,
    size_t *text_bytes)
{
    const uint32_t key = stronghold_ui_text_key(id);
    if (key == 0u)
        return false;
    return stronghold_locale_catalog_get(catalog, key, text, text_bytes);
}
