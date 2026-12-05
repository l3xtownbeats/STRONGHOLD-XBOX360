#ifndef STRONGHOLD_CONTROLLER_RUNTIME_H
#define STRONGHOLD_CONTROLLER_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>

#include "gamepad_state.h"
#include "pad_commands.h"
#include "xam_pad_adapter.h"

typedef struct {
    StrongholdGamepadState gamepad;
    StrongholdPadCommands commands;
    uint64_t last_frame;
    bool has_frame;
} StrongholdControllerRuntime;

typedef struct {
    StrongholdXamGamepadRaw raw;
    StrongholdGamepadSample sample;
    StrongholdGamepadState state;
    StrongholdPadCommandOutput command;
} StrongholdControllerFrame;

/* Initialize a deterministic controller runtime in IDLE mode. */
void stronghold_controller_runtime_init(StrongholdControllerRuntime *runtime);

/*
 * Consume exactly one monotonically increasing simulation frame.
 * The caller owns the 60 Hz scheduler and supplies its fixed frame ID.
 * Duplicate/out-of-order IDs are rejected without mutating runtime state.
 * Returns false for invalid pointers, invalid XAM snapshot, or rejected frame.
 */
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
    StrongholdControllerFrame *output);

#endif
