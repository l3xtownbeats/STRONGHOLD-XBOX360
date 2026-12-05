#include "xam_pad_adapter.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    const StrongholdXamGamepadRaw raw = {
        .buttons = (uint16_t)(
            STRONGHOLD_XAM_DPAD_UP | STRONGHOLD_XAM_DPAD_DOWN |
            STRONGHOLD_XAM_DPAD_LEFT | STRONGHOLD_XAM_DPAD_RIGHT |
            STRONGHOLD_XAM_START | STRONGHOLD_XAM_BACK |
            STRONGHOLD_XAM_LEFT_THUMB | STRONGHOLD_XAM_RIGHT_THUMB |
            STRONGHOLD_XAM_LEFT_SHOULDER | STRONGHOLD_XAM_RIGHT_SHOULDER |
            STRONGHOLD_XAM_GUIDE | STRONGHOLD_XAM_A | STRONGHOLD_XAM_B |
            STRONGHOLD_XAM_X | STRONGHOLD_XAM_Y),
        .left_trigger = 73u,
        .right_trigger = 201u,
        .thumb_lx = -12345,
        .thumb_ly = 23456,
        .thumb_rx = -30000,
        .thumb_ry = 32767
    };
    StrongholdGamepadSample sample = {0};

    assert(stronghold_xam_pad_translate(&raw, &sample));
    assert(sample.buttons == (uint16_t)0x7FFFu);
    assert(sample.left_trigger == 73u);
    assert(sample.right_trigger == 201u);
    assert(sample.left_x == -12345);
    assert(sample.left_y == 23456);
    assert(sample.right_x == -30000);
    assert(sample.right_y == 32767);

    /* Each face/shoulder/d-pad bit must be mapped explicitly, not copied raw. */
    const StrongholdXamGamepadRaw one_button = {
        .buttons = STRONGHOLD_XAM_A
    };
    assert(stronghold_xam_pad_translate(&one_button, &sample));
    assert(sample.buttons == STRONGHOLD_PAD_A);

    memset(&sample, 0xA5, sizeof(sample));
    assert(!stronghold_xam_pad_translate(NULL, &sample));
    assert(sample.buttons == 0u && sample.left_x == 0);
    assert(!stronghold_xam_pad_translate(&one_button, NULL));

    puts("PASS: verified XAM snapshot translation and explicit button masks");
    return 0;
}
