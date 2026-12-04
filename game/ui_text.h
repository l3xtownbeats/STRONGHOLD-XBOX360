#ifndef STRONGHOLD_UI_TEXT_H
#define STRONGHOLD_UI_TEXT_H

#include <stdint.h>

#include "locale_catalog.h"

/*
 * Semantic IDs for the original Stronghold 2001 UI string resources.
 * Keys were cross-checked against the private, SHA-256-locked Russian sh.tex
 * extraction. Keep source keys here rather than scattering numeric IDs
 * through rendering and game-interface code.
 */
typedef enum {
    STRONGHOLD_UI_TEXT_MAIN_MENU = 0,
    STRONGHOLD_UI_TEXT_CONTINUE,
    STRONGHOLD_UI_TEXT_LOAD_GAME,
    STRONGHOLD_UI_TEXT_SINGLE_PLAYER,
    STRONGHOLD_UI_TEXT_MULTIPLAYER,
    STRONGHOLD_UI_TEXT_SETTINGS,
    STRONGHOLD_UI_TEXT_EXIT,
    STRONGHOLD_UI_TEXT_BACK,
    STRONGHOLD_UI_TEXT_START_MISSION,
    STRONGHOLD_UI_TEXT_END_GAME,
    STRONGHOLD_UI_TEXT_COUNT
} StrongholdUiTextId;

/* Returns zero for an invalid semantic ID. */
uint32_t stronghold_ui_text_key(StrongholdUiTextId id);

/* Returns a borrowed NUL-terminated UTF-8 value from the validated catalog. */
bool stronghold_ui_text_get(
    const StrongholdLocaleCatalog *catalog,
    StrongholdUiTextId id,
    const char **text,
    size_t *text_bytes);

#endif
