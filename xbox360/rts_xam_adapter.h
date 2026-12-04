#ifndef STRONGHOLD_RTS_XAM_ADAPTER_H
#define STRONGHOLD_RTS_XAM_ADAPTER_H

#include <stdint.h>
#include "rts_input.h"

/* Xbox XAM/XInput button masks as exposed by INPUT_GAMEPAD.buttons. */
enum {
    STRONGHOLD_XAM_DPAD_UP = 0x0001u,
    STRONGHOLD_XAM_DPAD_DOWN = 0x0002u,
    STRONGHOLD_XAM_DPAD_LEFT = 0x0004u,
    STRONGHOLD_XAM_DPAD_RIGHT = 0x0008u,
    STRONGHOLD_XAM_START = 0x0010u,
    STRONGHOLD_XAM_BACK = 0x0020u,
    STRONGHOLD_XAM_LB = 0x0100u,
    STRONGHOLD_XAM_RB = 0x0200u,
    STRONGHOLD_XAM_A = 0x1000u,
    STRONGHOLD_XAM_B = 0x2000u,
    STRONGHOLD_XAM_X = 0x4000u,
    STRONGHOLD_XAM_Y = 0x8000u
};

void stronghold_rts_xam_sample_build(
    StrongholdRtsPadSample *sample,
    uint16_t xam_buttons,
    int16_t left_x, int16_t left_y,
    int16_t right_x, int16_t right_y,
    uint8_t left_trigger, uint8_t right_trigger);

#endif
