#ifndef STRONGHOLD_MAIN_MENU_TEXT_H
#define STRONGHOLD_MAIN_MENU_TEXT_H

#include "localization.h"

typedef enum {
    STRONGHOLD_MAIN_MENU_ATLAS_FRONT_END = 0,
    STRONGHOLD_MAIN_MENU_ATLAS_INTERFACE_BUTTONS = 1
} StrongholdMainMenuAtlas;

typedef struct {
    uint16_t x;
    uint16_t y;
    StrongholdMainMenuAtlas atlas;
    uint8_t inactive_frame;
    uint8_t glare_first_frame;
    uint8_t glare_order;
    bool has_glare;
} StrongholdMainMenuButtonLayout;

typedef struct {
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    uint8_t source_entry;
} StrongholdMainMenuSpriteRect;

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
 * Semantic keys for the eight original Stronghold 2001 front-end buttons.
 * The section/index pairs were cross-checked against Sourcehold's MIT-licensed
 * src/GUI/MainMenu.cpp. This maps text only; it does not implement hit regions,
 * focus/selection or button actions.
 */
/* Returns the source-backed reference-canvas coordinates and GM1 frame metadata. */
bool stronghold_main_menu_button_layout(
    StrongholdMainMenuItem item,
    StrongholdMainMenuButtonLayout *layout);

/* Exact atlas rectangle for the inactive or active HD GM1 frame. */
bool stronghold_main_menu_sprite_rect(
    StrongholdMainMenuItem item,
    bool active,
    StrongholdMainMenuSpriteRect *rect);

/* Move one item in the eight-button focus ring; direction must be +/-1. */
StrongholdMainMenuItem stronghold_main_menu_focus_step(
    StrongholdMainMenuItem current,
    int32_t direction);

bool stronghold_main_menu_text_key(
    StrongholdMainMenuItem item,
    uint16_t *section,
    uint32_t *index);

bool stronghold_main_menu_text_get_utf8(
    const StrongholdLocalization *localization,
    StrongholdMainMenuItem item,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

#endif
