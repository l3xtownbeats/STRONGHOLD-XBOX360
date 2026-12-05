#include "controller_runtime.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static StrongholdXamGamepadRaw buttons(uint16_t mask)
{
    StrongholdXamGamepadRaw raw = {0};
    raw.buttons = mask;
    return raw;
}

int main(void)
{
    StrongholdControllerRuntime runtime;
    StrongholdControllerFrame frame;
    StrongholdXamGamepadRaw raw = buttons(STRONGHOLD_XAM_DPAD_UP);

    stronghold_controller_runtime_init(&runtime);
    memset(&frame, 0, sizeof(frame));

    assert(stronghold_controller_runtime_tick(
        &runtime, &raw, 100u, 1280u, 720u,
        2 << 16, 3 << 16, 100 << 16, 100 << 16, &frame));
    assert(frame.command.mode == STRONGHOLD_CONTROL_BUILD);
    assert((frame.command.actions & STRONGHOLD_ACTION_CATEGORY_CHANGED) != 0u);
    assert(frame.command.category == STRONGHOLD_BUILD_DEFENCE);
    assert(runtime.gamepad.mode == STRONGHOLD_CONTROL_BUILD);

    /* The same fixed frame cannot be applied twice. */
    const uint64_t accepted_frame = runtime.last_frame;
    assert(!stronghold_controller_runtime_tick(
        &runtime, &raw, 100u, 1280u, 720u,
        2 << 16, 3 << 16, 100 << 16, 100 << 16, &frame));
    assert(runtime.last_frame == accepted_frame);

    /* An out-of-order frame is rejected; next frame advances exactly once. */
    assert(!stronghold_controller_runtime_tick(
        &runtime, &raw, 99u, 1280u, 720u,
        2 << 16, 3 << 16, 100 << 16, 100 << 16, &frame));
    raw = buttons(0u);
    assert(stronghold_controller_runtime_tick(
        &runtime, &raw, 101u, 1280u, 720u,
        2 << 16, 3 << 16, 100 << 16, 100 << 16, &frame));

    /* Back enters MENU; menu mode is applied to state on the same tick boundary. */
    raw = buttons(STRONGHOLD_XAM_BACK);
    assert(stronghold_controller_runtime_tick(
        &runtime, &raw, 102u, 1280u, 720u,
        2 << 16, 3 << 16, 100 << 16, 100 << 16, &frame));
    assert((frame.command.actions & STRONGHOLD_ACTION_PAUSE_MENU) != 0u);
    assert(runtime.gamepad.mode == STRONGHOLD_CONTROL_MENU);

    /* Invalid viewport / null pointers are rejected without consuming a frame. */
    const uint64_t before_invalid = runtime.last_frame;
    assert(!stronghold_controller_runtime_tick(
        &runtime, &raw, 103u, 0u, 720u,
        2 << 16, 3 << 16, 100 << 16, 100 << 16, &frame));
    assert(runtime.last_frame == before_invalid);
    assert(!stronghold_controller_runtime_tick(
        &runtime, NULL, 103u, 1280u, 720u,
        2 << 16, 3 << 16, 100 << 16, 100 << 16, &frame));

    puts("PASS: fixed-frame controller runtime sequencing and rejection");
    return 0;
}
