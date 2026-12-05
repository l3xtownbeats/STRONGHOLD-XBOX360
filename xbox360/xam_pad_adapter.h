#ifndef STRONGHOLD_XAM_PAD_ADAPTER_H
#define STRONGHOLD_XAM_PAD_ADAPTER_H

#include <stdbool.h>
#include <stdint.h>

#include "gamepad_state.h"

/*
 * Plain-C snapshot of INPUT_GAMEPAD from the pinned XSDK kernel.h.
 * The field layout and XAM button masks are verified against XSDK
 * revision 7ae10f3d8425e2d5088ecf0523ffcb49f3ec565c.
 *
 * Keeping this POD independent of XSDK headers lets the translator run in
 * strict host tests; main.c copies fields from INPUT_STATE.gamepad exactly.
 */
typedef struct {
    uint16_t buttons;
    uint8_t left_trigger;
    uint8_t right_trigger;
    int16_t thumb_lx;
    int16_t thumb_ly;
    int16_t thumb_rx;
    int16_t thumb_ry;
} StrongholdXamGamepadRaw;

/* INPUT_GAMEPAD.buttons masks from the pinned XSDK kernel.h. */
enum {
    STRONGHOLD_XAM_DPAD_UP       = 0x0001u,
    STRONGHOLD_XAM_DPAD_DOWN     = 0x0002u,
    STRONGHOLD_XAM_DPAD_LEFT     = 0x0004u,
    STRONGHOLD_XAM_DPAD_RIGHT    = 0x0008u,
    STRONGHOLD_XAM_START         = 0x0010u,
    STRONGHOLD_XAM_BACK          = 0x0020u,
    STRONGHOLD_XAM_LEFT_THUMB    = 0x0040u,
    STRONGHOLD_XAM_RIGHT_THUMB   = 0x0080u,
    STRONGHOLD_XAM_LEFT_SHOULDER = 0x0100u,
    STRONGHOLD_XAM_RIGHT_SHOULDER= 0x0200u,
    STRONGHOLD_XAM_GUIDE         = 0x0400u,
    STRONGHOLD_XAM_A             = 0x1000u,
    STRONGHOLD_XAM_B             = 0x2000u,
    STRONGHOLD_XAM_X             = 0x4000u,
    STRONGHOLD_XAM_Y             = 0x8000u
};

/* Returns false for null arguments; otherwise fills the portable gamepad sample. */
bool stronghold_xam_pad_translate(
    const StrongholdXamGamepadRaw *raw,
    StrongholdGamepadSample *sample);

#endif
