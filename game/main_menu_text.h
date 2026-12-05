#ifndef STRONGHOLD_MAIN_MENU_TEXT_H
#define STRONGHOLD_MAIN_MENU_TEXT_H

#include "locale_runtime.h"

typedef enum {
    STRONGHOLD_MAIN_MENU_EXIT = 0,
    STRONGHOLD_MAIN_MENU_CREDITS,
    STRONGHOLD_MAIN_MENU_TUTORIAL,
    STRONGHOLD_MAIN_MENU_COMBAT,
    STRONGHOLD_MAIN_MENU_ECONOMY,
    STRONGHOLD_MAIN_MENU_MAP_EDITOR,
    STRONGHOLD_MAIN_MENU_LOAD_GAME,
    STRONGHOLD_MAIN_MENU_SETTINGS,
    STRONGHOLD_MAIN_MENU_ITEM_COUNT
} StrongholdMainMenuItem;

/*
 * Semantic key table for the eight original Stronghold 2001 front-end buttons.
 * Section/index pairs were cross-checked against Sourcehold's MIT-licensed
 * src/GUI/MainMenu.cpp lookup table at commit
 * 779cc325103148eb85f1ae16790c196d50d5059e.
 *
 * This maps labels only. It does not implement the original button graphics,
 * hit regions, UI state machine or game actions.
 */
bool stronghold_main_menu_text_key(
    StrongholdMainMenuItem item,
    uint16_t *section,
    uint32_t *index);

bool stronghold_main_menu_text_get_utf8(
    const StrongholdLocaleRuntime *locale,
    StrongholdMainMenuItem item,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

#endif
