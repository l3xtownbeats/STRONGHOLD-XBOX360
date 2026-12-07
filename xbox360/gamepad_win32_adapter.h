#ifndef STRONGHOLD_GAMEPAD_WIN32_ADAPTER_H
#define STRONGHOLD_GAMEPAD_WIN32_ADAPTER_H

#include <stdbool.h>

#include "gamepad_state.h"
#include "pad_commands.h"
#include "win32_hle.h"

/*
 * Translate one normalized physical XAM sample into the PC game's ordinary
 * USER32 keyboard, mouse-button, cursor and wheel events.
 *
 * The PE guest remains authoritative for menus and game actions: this adapter
 * provides the host-device compatibility layer only. It never fabricates a
 * successful build, unit order, resource transaction or simulation callback.
 */
bool stronghold_gamepad_win32_apply(
    StrongholdWin32HleContext *guest,
    const StrongholdGamepadSample *sample,
    const StrongholdGamepadState *state,
    const StrongholdPadCommandOutput *commands);

/* Releases only keys/buttons previously injected by the host mapping. */
bool stronghold_gamepad_win32_release(StrongholdWin32HleContext *guest);

#endif
