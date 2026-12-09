#ifndef STRONGHOLD_GAMEPAD_WIN32_ADAPTER_H
#define STRONGHOLD_GAMEPAD_WIN32_ADAPTER_H

#include <stdbool.h>

#include "gamepad_state.h"
#include "pad_commands.h"
#include "win32_hle.h"

/*
 * Translate one normalized physical XAM sample into the PC game's ordinary
 * USER32 mouse/keyboard/cursor/wheel events.
 *
 * A/X intentionally map to the original PC left/right mouse buttons. Holding
 * X preserves the guest's native right-button camera-tool gesture. The PE
 * guest remains authoritative for menus and game actions: this adapter never
 * fabricates build success, unit orders, resource transactions or simulation.
 */
bool stronghold_gamepad_win32_apply(
    StrongholdWin32HleContext *guest,
    const StrongholdGamepadSample *sample,
    const StrongholdGamepadState *state,
    const StrongholdPadCommandOutput *commands);

/* Releases only keys/buttons previously injected by the host mapping. */
bool stronghold_gamepad_win32_release(StrongholdWin32HleContext *guest);

#endif
