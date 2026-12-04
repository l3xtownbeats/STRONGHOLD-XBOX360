#include "rts_xam_adapter.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    StrongholdRtsPadSample sample;
    stronghold_rts_xam_sample_build(
        &sample,
        STRONGHOLD_XAM_A | STRONGHOLD_XAM_B | STRONGHOLD_XAM_X |
        STRONGHOLD_XAM_Y | STRONGHOLD_XAM_START | STRONGHOLD_XAM_BACK |
        STRONGHOLD_XAM_LB | STRONGHOLD_XAM_RB |
        STRONGHOLD_XAM_DPAD_UP | STRONGHOLD_XAM_DPAD_DOWN |
        STRONGHOLD_XAM_DPAD_LEFT | STRONGHOLD_XAM_DPAD_RIGHT,
        -32768, 1234, 2345, -32768, 77u, 188u);

    const uint32_t expected =
        STRONGHOLD_RTS_BUTTON_A | STRONGHOLD_RTS_BUTTON_B |
        STRONGHOLD_RTS_BUTTON_X | STRONGHOLD_RTS_BUTTON_Y |
        STRONGHOLD_RTS_BUTTON_START | STRONGHOLD_RTS_BUTTON_BACK |
        STRONGHOLD_RTS_BUTTON_LB | STRONGHOLD_RTS_BUTTON_RB |
        STRONGHOLD_RTS_BUTTON_UP | STRONGHOLD_RTS_BUTTON_DOWN |
        STRONGHOLD_RTS_BUTTON_LEFT | STRONGHOLD_RTS_BUTTON_RIGHT;
    assert(sample.buttons == expected);
    assert(sample.left_x == -32768 && sample.left_y == 1234);
    assert(sample.right_x == 2345 && sample.right_y == -32768);
    assert(sample.left_trigger == 77u && sample.right_trigger == 188u);

    stronghold_rts_xam_sample_build(&sample, 0u, 0, 0, 0, 0, 0u, 0u);
    assert(sample.buttons == 0u);
    assert(sample.left_x == 0 && sample.right_y == 0);

    stronghold_rts_xam_sample_build(NULL, 0u, 0, 0, 0, 0, 0u, 0u);
    puts("XAM to RTS controller adapter tests: PASS");
    return 0;
}
