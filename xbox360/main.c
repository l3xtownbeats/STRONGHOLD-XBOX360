// Xbox 360 bring-up probe for the Stronghold port.
// This is deliberately not the game yet: it verifies native XEX packaging,
// Xenos frame presentation, and XAM controller input before engine work begins.

#include <stdbool.h>
#include <stdint.h>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/splash.h"

enum {
    SPLASH_MS = 600,
    BUFFERS = 2,
    SWAP_INTERVAL = 1,
    BEGIN_TIMEOUT_MS = 5000,
    CLEAR_ARGB = 0xFF182030
};

static uint32_t channel_from_stick(int16_t value)
{
    return (uint32_t)((int32_t)value + 32768) >> 8;
}

static uint32_t controller_colour(const INPUT_GAMEPAD *pad)
{
    const uint32_t dim = 255u - (uint32_t)pad->left_trigger;
    const uint32_t red = channel_from_stick(pad->thumb_lx);
    const uint32_t green = channel_from_stick(pad->thumb_ry);
    const uint32_t blue = (uint32_t)pad->right_trigger;

    return 0xFF000000u |
           ((red * dim / 255u) << 16) |
           ((green * dim / 255u) << 8) |
           (blue * dim / 255u);
}

int main(void)
{
    xsdk_log_write("Stronghold Xbox 360 probe: A working native XEX is not the game port.");

    NTSTATUS status = xsdk_splash_show(SPLASH_MS);
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: splash returned 0x%08X", (unsigned)status);

    status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
        return 1;
    }

    uint32_t width = 0;
    uint32_t height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_present_open failed: 0x%08X", (unsigned)status);
        (void)xsdk_gpu_close();
        return 1;
    }

    xsdk_log_write("probe: display=%ux%u; left stick=red/green, right trigger=blue, A=rumble not used, Back=exit",
                   (unsigned)width, (unsigned)height);

    bool input_seen = false;
    bool running = true;
    while (running) {
        uint32_t clear = CLEAR_ARGB;
        INPUT_STATE input = { 0 };

        if (XamInputGetState(0, 0, &input) == ERROR_SUCCESS) {
            input_seen = true;
            if ((input.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0)
                running = false;
            clear = controller_colour(&input.gamepad);
        }

        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("probe: xsdk_present_begin failed: 0x%08X", (unsigned)status);
            break;
        }

        xsdk_gpu_resolve(address, width, height, clear);
        xsdk_present_end();
    }

    xsdk_present_close();
    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: xsdk_gpu_close failed: 0x%08X", (unsigned)status);

    xsdk_log_write("probe: controller state %s; finished", input_seen ? "received" : "not received");
    return NT_SUCCESS(status) ? 0 : 1;
}
