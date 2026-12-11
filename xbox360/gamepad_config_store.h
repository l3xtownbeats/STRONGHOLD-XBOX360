#ifndef STRONGHOLD_GAMEPAD_CONFIG_STORE_H
#define STRONGHOLD_GAMEPAD_CONFIG_STORE_H

#include <stdbool.h>

#include "gamepad_config.h"

/* User profile path is private title data, never shared with game assets. */
#define STRONGHOLD_GAMEPAD_CONFIG_PATH "game:/GameData/config/gamepad.bin"

bool stronghold_gamepad_config_load_profile(StrongholdGamepadConfig *config);
bool stronghold_gamepad_config_save_profile(const StrongholdGamepadConfig *config);

#endif
