#include "rts_xam_adapter.h"

#include <stddef.h>

static void map_button(uint16_t source, uint16_t mask,
                       uint32_t destination, uint32_t *buttons)
{
    if ((source & mask) != 0u)
        *buttons |= destination;
}

void stronghold_rts_xam_sample_build(
    StrongholdRtsPadSample *sample,
    uint16_t xam_buttons,
    int16_t left_x, int16_t left_y,
    int16_t right_x, int16_t right_y,
    uint8_t left_trigger, uint8_t right_trigger)
{
    if (sample == NULL)
        return;

    *sample = (StrongholdRtsPadSample){0};
    sample->left_x = left_x;
    sample->left_y = left_y;
    sample->right_x = right_x;
    sample->right_y = right_y;
    sample->left_trigger = left_trigger;
    sample->right_trigger = right_trigger;

    map_button(xam_buttons, STRONGHOLD_XAM_A,
               STRONGHOLD_RTS_BUTTON_A, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_B,
               STRONGHOLD_RTS_BUTTON_B, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_X,
               STRONGHOLD_RTS_BUTTON_X, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_Y,
               STRONGHOLD_RTS_BUTTON_Y, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_START,
               STRONGHOLD_RTS_BUTTON_START, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_BACK,
               STRONGHOLD_RTS_BUTTON_BACK, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_LB,
               STRONGHOLD_RTS_BUTTON_LB, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_RB,
               STRONGHOLD_RTS_BUTTON_RB, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_DPAD_UP,
               STRONGHOLD_RTS_BUTTON_UP, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_DPAD_DOWN,
               STRONGHOLD_RTS_BUTTON_DOWN, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_DPAD_LEFT,
               STRONGHOLD_RTS_BUTTON_LEFT, &sample->buttons);
    map_button(xam_buttons, STRONGHOLD_XAM_DPAD_RIGHT,
               STRONGHOLD_RTS_BUTTON_RIGHT, &sample->buttons);
}
