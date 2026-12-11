// K4: SDL3 gamepad input and a native Xenos clear/present loop.
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "xsdk/gpu.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"
#include "gamepad_state.h"
#include "pad_commands.h"
#include "camera.h"

enum { K4_BUFFERS = 2, K4_SWAP_INTERVAL = 1, K4_BEGIN_TIMEOUT_MS = 5000 };

typedef struct {
    SDL_Gamepad *handle;
    SDL_JoystickID id;
    StrongholdGamepadSample sample;
} K4Pad;

static K4Pad pads[4];
static StrongholdGamepadState controller_state;
static StrongholdPadCommands controller_commands;
static StrongholdPadCommandOutput controller_output;
static StrongholdCamera zoom_camera;
static HANDLE fault_log_handle;
static uint32_t simulation_frame;

static K4Pad *k4_primary_pad(void)
{
    for (size_t i = 0u; i < 4u; ++i)
        if (pads[i].handle != NULL)
            return &pads[i];
    return NULL;
}

static void k4_neutralize_controller_input(void)
{
    stronghold_gamepad_neutralize(&controller_state);
    stronghold_pad_commands_neutralize(&controller_commands);
    controller_output = (StrongholdPadCommandOutput){0};
}

static NTSTATUS k4_open_fault_log(void)
{
    static const char *const paths[] = {
        "device:\\storage\\StrongholdXbox360.log"
    };
    static const uint64_t reserve_bytes = UINT64_C(64) * UINT64_C(1024);
    NTSTATUS last_status = STATUS_NOT_IMPLEMENTED;

    for (size_t i = 0u; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        const size_t path_bytes = strlen(paths[i]);
        const ANSI_STRING name = {
            .length = (uint16_t)path_bytes,
            .maximum_length = (uint16_t)(path_bytes + 1u),
            .pointer = paths[i]
        };
        const HANDLE root = OB_DOS_DEVICES;
        const OBJECT_ATTRIBUTES attributes = {
            .root_directory = root,
            .name = &name,
            .attributes = 0u
        };
        IO_STATUS_BLOCK io_status = {0};
        last_status = NtCreateFile(
            &fault_log_handle, GENERIC_WRITE | SYNCHRONIZE,
            &attributes, &io_status, &reserve_bytes,
            FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ, FILE_OVERWRITE_IF,
            FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE);
        if (NT_SUCCESS(last_status))
            return last_status;
    }

    fault_log_handle = 0u;
    return last_status;
}

static void k4_write_fault_record(const char *record)
{
    if (fault_log_handle == 0u || record == NULL)
        return;

    size_t bytes = strlen(record);
    if (bytes > 384u)
        bytes = 384u;

    IO_STATUS_BLOCK io_status = {0};
    (void)NtWriteFile(fault_log_handle, 0u, NULL, NULL, &io_status,
                      record, (uint32_t)bytes, NULL);
    static const char newline[] = "\r\n";
    (void)NtWriteFile(fault_log_handle, 0u, NULL, NULL, &io_status,
                      newline, (uint32_t)(sizeof(newline) - 1u), NULL);
}

static void k4_report_fault(const char *operation, uint32_t status)
{
    char record[160];
    (void)snprintf(record, sizeof(record),
                   "K4 FATAL operation=%s status=0x%08X",
                   operation, (unsigned)status);
    k4_write_fault_record(record);
    xsdk_log_write("%s", record);
}

static void k4_close_logs(void)
{
    k4_write_fault_record("K4: orderly shutdown");
    if (fault_log_handle != 0u) {
        (void)NtClose(fault_log_handle);
        fault_log_handle = 0u;
    }
    xsdk_log_close();
}

static uint16_t k4_read_buttons(SDL_Gamepad *gamepad)
{
    uint16_t buttons = 0u;
#define K4_MAP_BUTTON(sdl_button, sh_button) \
    do { if (SDL_GetGamepadButton(gamepad, (sdl_button))) buttons |= (uint16_t)(sh_button); } while (0)
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_SOUTH, STRONGHOLD_PAD_A);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_EAST, STRONGHOLD_PAD_B);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_WEST, STRONGHOLD_PAD_X);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_NORTH, STRONGHOLD_PAD_Y);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_START, STRONGHOLD_PAD_START);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_BACK, STRONGHOLD_PAD_BACK);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_LEFT_STICK, STRONGHOLD_PAD_L3);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_RIGHT_STICK, STRONGHOLD_PAD_R3);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, STRONGHOLD_PAD_LB);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, STRONGHOLD_PAD_RB);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_DPAD_UP, STRONGHOLD_PAD_DPAD_UP);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_DPAD_DOWN, STRONGHOLD_PAD_DPAD_DOWN);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_DPAD_LEFT, STRONGHOLD_PAD_DPAD_LEFT);
    K4_MAP_BUTTON(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, STRONGHOLD_PAD_DPAD_RIGHT);
#undef K4_MAP_BUTTON
    return buttons;
}

static uint8_t k4_trigger_u8(SDL_Gamepad *gamepad, SDL_GamepadAxis axis)
{
    const int32_t raw = SDL_GetGamepadAxis(gamepad, axis);
    const int32_t positive = raw < 0 ? 0 : (raw > 32767 ? 32767 : raw);
    return (uint8_t)((positive * 255 + 16383) / 32767);
}

static StrongholdGamepadSample k4_read_sample(SDL_Gamepad *gamepad)
{
    StrongholdGamepadSample sample = {0};
    if (gamepad == NULL)
        return sample;
    sample.left_x = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX);
    sample.left_y = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY);
    sample.right_x = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTX);
    sample.right_y = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTY);
    sample.buttons = k4_read_buttons(gamepad);
    sample.left_trigger = k4_trigger_u8(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    sample.right_trigger = k4_trigger_u8(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    return sample;
}

static bool k4_sample_equal(const StrongholdGamepadSample *a,
                            const StrongholdGamepadSample *b)
{
    return a->left_x == b->left_x && a->left_y == b->left_y &&
        a->right_x == b->right_x && a->right_y == b->right_y &&
        a->buttons == b->buttons && a->left_trigger == b->left_trigger &&
        a->right_trigger == b->right_trigger;
}

static const char *k4_context_name(StrongholdPadContext context)
{
    switch (context) {
    case STRONGHOLD_PAD_CONTEXT_IDLE: return "IDLE";
    case STRONGHOLD_PAD_CONTEXT_BUILD: return "BUILD";
    case STRONGHOLD_PAD_CONTEXT_SQUAD: return "SQUAD";
    case STRONGHOLD_PAD_CONTEXT_TEMPLATE: return "TEMPLATE";
    case STRONGHOLD_PAD_CONTEXT_MENU: return "MENU";
    case STRONGHOLD_PAD_CONTEXT_PAUSE: return "PAUSE";
    case STRONGHOLD_PAD_CONTEXT_SETTINGS: return "SETTINGS";
    default: return "INVALID";
    }
}

static const char *k4_category_name(StrongholdBuildCategory category)
{
    switch (category) {
    case STRONGHOLD_BUILD_CATEGORY_DEFENSE: return "DEFENSE";
    case STRONGHOLD_BUILD_CATEGORY_FOOD: return "FOOD";
    case STRONGHOLD_BUILD_CATEGORY_MILITARY: return "MILITARY";
    case STRONGHOLD_BUILD_CATEGORY_SUPPORT: return "SUPPORT";
    default: return "NONE";
    }
}

static const char *k4_zoom_name(uint8_t level)
{
    switch (level) {
    case 0u: return "FAR";
    case 1u: return "MEDIUM";
    case 2u: return "NEAR";
    default: return "INVALID";
    }
}

static const char *k4_order_name(bool patrol_mode, bool attack_mode)
{
    if (attack_mode) return "ATTACK";
    if (patrol_mode) return "PATROL";
    return "HOLD";
}

static void k4_set_zoom_preset(StrongholdCamera *camera, uint8_t level)
{
    if (camera == NULL)
        return;
    switch (level) {
    case 0u: camera->zoom_q16 = STRONGHOLD_CAMERA_ZOOM_ONE_Q16 / 2; break;
    case 1u: camera->zoom_q16 = STRONGHOLD_CAMERA_ZOOM_ONE_Q16; break;
    case 2u: camera->zoom_q16 = STRONGHOLD_CAMERA_ZOOM_ONE_Q16 * 2; break;
    default: return;
    }
    camera->zoom_remainder = 0;
}

static StrongholdGamepadSample k4_first_connected_sample(void)
{
    for (size_t i = 0u; i < 4u; ++i)
        if (pads[i].handle != NULL)
            return pads[i].sample;
    return (StrongholdGamepadSample){0};
}

static void k4_update_controller(uint32_t width, uint32_t height)
{
    const StrongholdGamepadSample sample = k4_first_connected_sample();
    ++simulation_frame;

    const bool menu_context =
        controller_commands.context == STRONGHOLD_PAD_CONTEXT_MENU ||
        controller_commands.context == STRONGHOLD_PAD_CONTEXT_PAUSE ||
        controller_commands.context == STRONGHOLD_PAD_CONTEXT_SETTINGS;
    const bool cursor_context =
        controller_commands.context == STRONGHOLD_PAD_CONTEXT_BUILD ||
        controller_commands.context == STRONGHOLD_PAD_CONTEXT_SQUAD ||
        controller_commands.context == STRONGHOLD_PAD_CONTEXT_TEMPLATE;
    const bool camera_boost =
        !menu_context &&
        controller_commands.context != STRONGHOLD_PAD_CONTEXT_SQUAD &&
        (sample.buttons & (STRONGHOLD_PAD_LB | STRONGHOLD_PAD_RB)) != 0u;
    const bool consume_right_y =
        stronghold_pad_commands_will_consume_right_y(
            &controller_commands, simulation_frame, &sample);
    const int32_t camera_speed_fp =
        menu_context ? 0 :
        (camera_boost ? (3 * 65536 * 13) / 10 : 3 * 65536);
    const int32_t cursor_speed_fp = cursor_context ? 4 * 65536 : 0;
    stronghold_gamepad_update_masked(
        &controller_state, &sample, width, height,
        cursor_speed_fp, camera_speed_fp,
        INT32_MAX, INT32_MAX, consume_right_y);

    stronghold_pad_commands_update(
        &controller_commands, &controller_state, simulation_frame,
        0u, &sample, &controller_output);

    if ((controller_output.actions & STRONGHOLD_ACTION_ZOOM_CYCLE) != 0u)
        k4_set_zoom_preset(&zoom_camera, controller_output.zoom_level);
    if ((controller_output.actions & STRONGHOLD_ACTION_ZOOM_FINE) != 0u)
        stronghold_camera_zoom_step(
            &zoom_camera, controller_output.zoom_axis_q1000, 512);

    if (controller_output.actions != 0u) {
        char record[256];
        (void)snprintf(record, sizeof(record),
            "K4_INPUT frame=%u state=%s actions=0x%08X category=%s group=%u order=%s zoom=%s focus=%d,%d camera=%d,%d",
            (unsigned)simulation_frame,
            k4_context_name(controller_output.context),
            (unsigned)controller_output.actions,
            k4_category_name(controller_output.category),
            (unsigned)controller_output.selected_group,
            k4_order_name(controller_output.patrol_mode, controller_output.attack_mode),
            k4_zoom_name(controller_output.zoom_level),
            (int)(controller_state.cursor_x_fp >> 16),
            (int)(controller_state.cursor_y_fp >> 16),
            (int)(controller_state.camera_x_fp >> 16),
            (int)(controller_state.camera_y_fp >> 16));
        xsdk_log_write("%s", record);
        k4_write_fault_record(record);
    }
}

static void k4_draw_overlay(void)
{
    char overlay[640];
    (void)snprintf(overlay, sizeof(overlay),
        "STRONGHOLD XBOX 360 / K4 CONTROLLER DIAGNOSTIC\n"
        "STATE: %s  CATEGORY: %s  GROUP: %u  ORDER: %s  ZOOM: %s\n"
        "CAMERA: %d,%d  FOCUS: %d,%d  BOOST: %u\n"
        "ZOOM Q16: %d   WORLD VALIDATOR: NOT ATTACHED (NEUTRAL CUE)\n"
        "D-PAD: CATEGORY / MENU   A: CONFIRM   B: CANCEL / Bx2 RESET\n"
        "X: TEMPLATE   Y: BUILD / SQUAD   LB/RB: GROUP or CAMERA BOOST\n"
        "LT: ZOOM / PATROL-HOLD   RT: ATTACK / NEXT BUILDING\n"
        "SQUAD COMMANDS ARE INPUT-ONLY: NO RTS UNIT HOST IS ATTACHED\n"
        "K4 XENOS 720p FRAME: PASS   GUIDE: EXIT",
        k4_context_name(controller_output.context),
        k4_category_name(controller_output.category),
        (unsigned)controller_output.selected_group,
        k4_order_name(controller_output.patrol_mode, controller_output.attack_mode),
        k4_zoom_name(controller_output.zoom_level),
        (int)(controller_state.camera_x_fp >> 16),
        (int)(controller_state.camera_y_fp >> 16),
        (int)(controller_state.cursor_x_fp >> 16),
        (int)(controller_state.cursor_y_fp >> 16),
        (unsigned)controller_output.camera_boost,
        (int)zoom_camera.zoom_q16);
    xsdk_text_draw(24, 24, 1, 0xFFFFFFFFu, overlay);
    /* White marker only: the original world-placement validator is not attached. */
    xsdk_text_draw(
        (int32_t)(controller_state.cursor_x_fp >> 16) - 4,
        (int32_t)(controller_state.cursor_y_fp >> 16) - 4,
        1, 0xFFFFFFFFu, "+");
}

static K4Pad *pad_by_id(SDL_JoystickID id)
{
    for (size_t i = 0; i < 4; ++i)
        if (pads[i].handle != NULL && pads[i].id == id)
            return &pads[i];
    return NULL;
}

static void open_pad(SDL_JoystickID id)
{
    if (pad_by_id(id) != NULL)
        return;
    for (size_t i = 0; i < 4; ++i) {
        if (pads[i].handle == NULL) {
            K4Pad *const previous_primary = k4_primary_pad();
            pads[i].handle = SDL_OpenGamepad(id);
            if (pads[i].handle == NULL) {
                xsdk_log_write("K4: SDL_OpenGamepad(%u) failed: %s",
                               (unsigned)id, SDL_GetError());
                return;
            }
            pads[i].id = id;
            if (k4_primary_pad() != previous_primary)
                k4_neutralize_controller_input();
            xsdk_log_write("K4: pad[%u] connected id=%u name=%s",
                           (unsigned)i, (unsigned)id, SDL_GetGamepadName(pads[i].handle));
            return;
        }
    }
    xsdk_log_write("K4: ignoring controller id=%u; four slots occupied", (unsigned)id);
}

static void close_pad(SDL_JoystickID id)
{
    K4Pad *pad = pad_by_id(id);
    if (pad == NULL)
        return;
    K4Pad *const previous_primary = k4_primary_pad();
    xsdk_log_write("K4: pad id=%u disconnected", (unsigned)id);
    SDL_CloseGamepad(pad->handle);
    *pad = (K4Pad){ 0 };
    if (k4_primary_pad() != previous_primary)
        k4_neutralize_controller_input();
}

static bool pump_gamepad_events(void)
{
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT)
            return false;
        if (event.type == SDL_EVENT_GAMEPAD_ADDED)
            open_pad(event.gdevice.which);
        else if (event.type == SDL_EVENT_GAMEPAD_REMOVED)
            close_pad(event.gdevice.which);
        else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                 event.gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE) {
            xsdk_log_write("K4: Guide pressed; exiting");
            return false;
        }
    }

    for (size_t i = 0; i < 4; ++i) {
        K4Pad *pad = &pads[i];
        if (pad->handle == NULL)
            continue;
        const StrongholdGamepadSample sample = k4_read_sample(pad->handle);
        if (!k4_sample_equal(&sample, &pad->sample)) {
            xsdk_log_write(
                "K4: pad[%u] LS=%d,%d RS=%d,%d buttons=0x%04X LT=%u RT=%u",
                (unsigned)i, (int)sample.left_x, (int)sample.left_y,
                (int)sample.right_x, (int)sample.right_y,
                (unsigned)sample.buttons,
                (unsigned)sample.left_trigger, (unsigned)sample.right_trigger);
            pad->sample = sample;
        }
    }
    return true;
}

static void close_all_pads(void)
{
    for (size_t i = 0; i < 4; ++i) {
        if (pads[i].handle != NULL)
            SDL_CloseGamepad(pads[i].handle);
        pads[i] = (K4Pad){ 0 };
    }
}

int main(void)
{
    const NTSTATUS sdk_log_status = xsdk_log_open();
    const NTSTATUS fault_log_status = k4_open_fault_log();
    if (!NT_SUCCESS(fault_log_status))
        xsdk_log_write("K4: StrongholdXbox360.log open failed: 0x%08X",
                       (unsigned)fault_log_status);
    else
        k4_write_fault_record("K4: startup; native Xenos/SDL3 diagnostic");

    if (!NT_SUCCESS(sdk_log_status))
        k4_write_fault_record("K4: xsdk_log_open failed");

    stronghold_pad_commands_init(
        &controller_commands, STRONGHOLD_PAD_CONTEXT_IDLE);
    stronghold_camera_zoom_reset(&zoom_camera);
    xsdk_log_write("K4: SDL3 gamepads + Xenos 720p controller-router diagnostic; Guide exits");
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        k4_report_fault("SDL_Init", UINT32_MAX);
        xsdk_log_write("K4: SDL_Init detail: %s", SDL_GetError());
        k4_close_logs();
        return 1;
    }

    int device_count = 0;
    SDL_JoystickID *devices = SDL_GetGamepads(&device_count);
    if (devices != NULL) {
        for (int i = 0; i < device_count; ++i)
            open_pad(devices[i]);
        SDL_free(devices);
    }

    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        k4_report_fault("xsdk_gpu_open", (uint32_t)status);
        close_all_pads(); SDL_Quit(); k4_close_logs(); return 1;
    }
    status = xsdk_text_open();
    if (!NT_SUCCESS(status)) {
        k4_report_fault("xsdk_text_open", (uint32_t)status);
        (void)xsdk_gpu_close(); close_all_pads(); SDL_Quit(); k4_close_logs(); return 1;
    }

    uint32_t width = 0, height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, K4_BUFFERS, K4_SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        k4_report_fault("xsdk_present_open", (uint32_t)status);
        xsdk_text_close(); (void)xsdk_gpu_close(); close_all_pads();
        SDL_Quit(); k4_close_logs(); return 1;
    }
    xsdk_log_write("K4: display=%ux%u; RGBA8=%u bytes; colour+Z=%u bytes",
                   (unsigned)width, (unsigned)height,
                   (unsigned)(width * height * 4u), (unsigned)(width * height * 8u));
    controller_state.cursor_x_fp = (int32_t)((width / 2u) << 16);
    controller_state.cursor_y_fp = (int32_t)((height / 2u) << 16);

    uint32_t frames = 0;
    while (pump_gamepad_events()) {
        k4_update_controller(width, height);
        uint32_t address = 0;
        status = xsdk_present_begin(&address, K4_BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            k4_report_fault("xsdk_present_begin", (uint32_t)status);
            break;
        }
        const uint32_t clear = (frames & 60u) < 30u ? 0xFF203040u : 0xFF304020u;
        k4_draw_overlay();
        xsdk_gpu_resolve(address, width, height, clear);
        xsdk_present_end();
        ++frames;
    }

    xsdk_present_close();
    const NTSTATUS fence = xsdk_gpu_wait(xsdk_gpu_fence(), 1000);
    if (!NT_SUCCESS(fence))
        k4_report_fault("xsdk_gpu_wait_final", (uint32_t)fence);
    xsdk_text_close();
    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status))
        k4_report_fault("xsdk_gpu_close", (uint32_t)status);
    close_all_pads(); SDL_Quit();
    xsdk_log_write("K4: stopped after %u frames; GPU close=%s",
                   (unsigned)frames, NT_SUCCESS(status) ? "PASS" : "FAIL");
    k4_close_logs();
    return NT_SUCCESS(status) && NT_SUCCESS(fence) ? 0 : 1;
}
