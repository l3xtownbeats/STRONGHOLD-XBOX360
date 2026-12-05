#ifndef STRONGHOLD_SH_RADIAL_MENU_H
#define STRONGHOLD_SH_RADIAL_MENU_H

#include <stdbool.h>
#include <stdint.h>

#include "gamepad_state.h"

enum { SH_RADIAL_STICK_DEADZONE_RAW = 11468 };

typedef enum {
    SH_BUILD_BARRACKS = 0,
    SH_BUILD_ARCHERS,
    SH_BUILD_FARM,
    SH_BUILD_WALL,
    SH_BUILD_ITEM_COUNT
} sh_build_type_t;

typedef struct {
    bool active;
    uint8_t selected_index;
    int8_t navigation_direction;
    uint8_t navigation_repeat_countdown;
    sh_build_type_t items[SH_BUILD_ITEM_COUNT];
    bool pending_confirmation;
    sh_build_type_t pending_item;
} sh_radial_state_t;

typedef struct {
    bool opened;
    bool closed;
    bool confirmed;
    bool cancelled;
    bool active;
    uint8_t selected_index;
    sh_build_type_t selected_item;
} sh_radial_output_t;

/* Call once during input-system initialization. */
void sh_radial_init(sh_radial_state_t *state);

/*
 * Call once per input frame after stronghold_gamepad_update().
 * Button events come from pad->pressed (edge-triggered), while the left-stick
 * horizontal axis controls selection. The caller must route/consume the same
 * Y/A/B events so they are not also dispatched to another input context.
 */
void sh_radial_update(
    sh_radial_state_t *state,
    const StrongholdGamepadState *pad,
    const StrongholdGamepadSample *sample,
    sh_radial_output_t *output);

bool sh_radial_is_active(const sh_radial_state_t *state);
int8_t sh_radial_get_selected_index(const sh_radial_state_t *state);
sh_build_type_t sh_radial_get_selected_item(const sh_radial_state_t *state);

/* Returns a confirmed item once; does not execute a build operation. */
bool sh_radial_take_confirmed(
    sh_radial_state_t *state,
    sh_build_type_t *selected_item);

#endif
