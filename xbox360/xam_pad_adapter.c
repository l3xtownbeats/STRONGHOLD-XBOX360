#include "xam_pad_adapter.h"

#include <stddef.h>
#include <string.h>

static void map_button(
    uint16_t source_buttons,
    uint16_t source_mask,
    uint16_t target_mask,
    uint16_t *target_buttons)
{
    if ((source_buttons & source_mask) != 0u)
        *target_buttons = (uint16_t)(*target_buttons | target_mask);
}

bool stronghold_xam_pad_translate(
    const StrongholdXamGamepadRaw *raw,
    StrongholdGamepadSample *sample)
{
    if (sample == NULL)
        return false;

    memset(sample, 0, sizeof(*sample));
    if (raw == NULL)
        return false;

    map_button(raw->buttons, STRONGHOLD_XAM_A,
               STRONGHOLD_PAD_A, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_B,
               STRONGHOLD_PAD_B, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_X,
               STRONGHOLD_PAD_X, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_Y,
               STRONGHOLD_PAD_Y, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_START,
               STRONGHOLD_PAD_START, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_BACK,
               STRONGHOLD_PAD_BACK, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_LEFT_THUMB,
               STRONGHOLD_PAD_L3, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_RIGHT_THUMB,
               STRONGHOLD_PAD_R3, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_LEFT_SHOULDER,
               STRONGHOLD_PAD_LB, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_RIGHT_SHOULDER,
               STRONGHOLD_PAD_RB, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_GUIDE,
               STRONGHOLD_PAD_GUIDE, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_DPAD_UP,
               STRONGHOLD_PAD_DPAD_UP, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_DPAD_DOWN,
               STRONGHOLD_PAD_DPAD_DOWN, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_DPAD_LEFT,
               STRONGHOLD_PAD_DPAD_LEFT, &sample->buttons);
    map_button(raw->buttons, STRONGHOLD_XAM_DPAD_RIGHT,
               STRONGHOLD_PAD_DPAD_RIGHT, &sample->buttons);

    sample->left_trigger = raw->left_trigger;
    sample->right_trigger = raw->right_trigger;
    sample->left_x = raw->thumb_lx;
    sample->left_y = raw->thumb_ly;
    sample->right_x = raw->thumb_rx;
    sample->right_y = raw->thumb_ry;
    return true;
}
