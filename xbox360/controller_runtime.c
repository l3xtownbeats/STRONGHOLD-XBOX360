#include "controller_runtime.h"

#include <stddef.h>
#include <string.h>

void stronghold_controller_runtime_init(StrongholdControllerRuntime *runtime)
{
    if (runtime == NULL)
        return;
    memset(runtime, 0, sizeof(*runtime));
    stronghold_gamepad_set_mode(
        &runtime->gamepad, STRONGHOLD_CONTROL_IDLE);
    stronghold_pad_commands_init(&runtime->commands);
}

bool stronghold_controller_runtime_tick(
    StrongholdControllerRuntime *runtime,
    const StrongholdXamGamepadRaw *raw,
    uint64_t simulation_frame,
    uint32_t viewport_width,
    uint32_t viewport_height,
    int32_t focus_speed_fp,
    int32_t camera_speed_fp,
    int32_t camera_max_x_fp,
    int32_t camera_max_y_fp,
    StrongholdControllerFrame *output)
{
    if (runtime == NULL || raw == NULL || output == NULL ||
        viewport_width == 0u || viewport_height == 0u)
        return false;

    if (runtime->has_frame && simulation_frame <= runtime->last_frame)
        return false;

    StrongholdGamepadSample sample = {0};
    if (!stronghold_xam_pad_translate(raw, &sample))
        return false;

    stronghold_gamepad_update(
        &runtime->gamepad,
        &sample,
        viewport_width,
        viewport_height,
        focus_speed_fp,
        camera_speed_fp,
        camera_max_x_fp,
        camera_max_y_fp);

    StrongholdPadCommandOutput command = {0};
    stronghold_pad_commands_update(
        &runtime->commands,
        &runtime->gamepad,
        simulation_frame,
        &sample,
        &command);

    /* Mode changes take effect for the next tick, never retroactively. */
    stronghold_gamepad_set_mode(&runtime->gamepad, command.mode);

    runtime->last_frame = simulation_frame;
    runtime->has_frame = true;

    output->raw = *raw;
    output->sample = sample;
    output->state = runtime->gamepad;
    output->command = command;
    return true;
}
