// K4: SDL3 gamepad input and a native Xenos clear/present loop.
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

#include "xsdk/gpu.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"

enum { K4_BUFFERS = 2, K4_SWAP_INTERVAL = 1, K4_BEGIN_TIMEOUT_MS = 5000 };

typedef struct {
    SDL_Gamepad *handle;
    SDL_JoystickID id;
    int16_t lx, ly, rx, ry;
    bool a, b, x, y;
} K4Pad;

static K4Pad pads[4];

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
            pads[i].handle = SDL_OpenGamepad(id);
            if (pads[i].handle == NULL) {
                xsdk_log_write("K4: SDL_OpenGamepad(%u) failed: %s",
                               (unsigned)id, SDL_GetError());
                return;
            }
            pads[i].id = id;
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
    xsdk_log_write("K4: pad id=%u disconnected", (unsigned)id);
    SDL_CloseGamepad(pad->handle);
    *pad = (K4Pad){ 0 };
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
        const int16_t lx = (int16_t)SDL_GetGamepadAxis(pad->handle, SDL_GAMEPAD_AXIS_LEFTX);
        const int16_t ly = (int16_t)SDL_GetGamepadAxis(pad->handle, SDL_GAMEPAD_AXIS_LEFTY);
        const int16_t rx = (int16_t)SDL_GetGamepadAxis(pad->handle, SDL_GAMEPAD_AXIS_RIGHTX);
        const int16_t ry = (int16_t)SDL_GetGamepadAxis(pad->handle, SDL_GAMEPAD_AXIS_RIGHTY);
        const bool a = SDL_GetGamepadButton(pad->handle, SDL_GAMEPAD_BUTTON_SOUTH);
        const bool b = SDL_GetGamepadButton(pad->handle, SDL_GAMEPAD_BUTTON_EAST);
        const bool x = SDL_GetGamepadButton(pad->handle, SDL_GAMEPAD_BUTTON_WEST);
        const bool y = SDL_GetGamepadButton(pad->handle, SDL_GAMEPAD_BUTTON_NORTH);
        if (lx != pad->lx || ly != pad->ly || rx != pad->rx || ry != pad->ry ||
            a != pad->a || b != pad->b || x != pad->x || y != pad->y) {
            xsdk_log_write("K4: pad[%u] axes=%d,%d,%d,%d buttons A=%u B=%u X=%u Y=%u",
                           (unsigned)i, (int)lx, (int)ly, (int)rx, (int)ry,
                           (unsigned)a, (unsigned)b, (unsigned)x, (unsigned)y);
            pad->lx = lx; pad->ly = ly; pad->rx = rx; pad->ry = ry;
            pad->a = a; pad->b = b; pad->x = x; pad->y = y;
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
    xsdk_log_write("K4: SDL3 gamepads + Xenos 720p clear loop; Guide exits");
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        xsdk_log_write("K4: SDL_Init failed: %s", SDL_GetError());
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
        xsdk_log_write("K4: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
        close_all_pads(); SDL_Quit(); return 1;
    }
    status = xsdk_text_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("K4: xsdk_text_open failed: 0x%08X", (unsigned)status);
        (void)xsdk_gpu_close(); close_all_pads(); SDL_Quit(); return 1;
    }

    uint32_t width = 0, height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, K4_BUFFERS, K4_SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("K4: xsdk_present_open failed: 0x%08X", (unsigned)status);
        xsdk_text_close(); (void)xsdk_gpu_close(); close_all_pads(); SDL_Quit(); return 1;
    }
    xsdk_log_write("K4: display=%ux%u; RGBA8=%u bytes; colour+Z=%u bytes",
                   (unsigned)width, (unsigned)height,
                   (unsigned)(width * height * 4u), (unsigned)(width * height * 8u));

    uint32_t frames = 0;
    while (pump_gamepad_events()) {
        uint32_t address = 0;
        status = xsdk_present_begin(&address, K4_BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("K4: present_begin failed: 0x%08X", (unsigned)status);
            break;
        }
        const uint32_t clear = (frames & 60u) < 30u ? 0xFF203040u : 0xFF304020u;
        xsdk_text_draw(24, 24, 1, 0xFFFFFFFFu,
                       "STRONGHOLD XBOX 360 / K4\nXENOS 720p FRAME: PASS\nSDL GAMEPAD INPUT: ACTIVE\nGUIDE: EXIT");
        xsdk_gpu_resolve(address, width, height, clear);
        xsdk_present_end();
        ++frames;
    }

    xsdk_present_close();
    const NTSTATUS fence = xsdk_gpu_wait(xsdk_gpu_fence(), 1000);
    if (!NT_SUCCESS(fence))
        xsdk_log_write("K4: final GPU fence failed: 0x%08X", (unsigned)fence);
    xsdk_text_close();
    status = xsdk_gpu_close();
    close_all_pads(); SDL_Quit();
    xsdk_log_write("K4: stopped after %u frames; GPU close=%s",
                   (unsigned)frames, NT_SUCCESS(status) ? "PASS" : "FAIL");
    return NT_SUCCESS(status) && NT_SUCCESS(fence) ? 0 : 1;
}
