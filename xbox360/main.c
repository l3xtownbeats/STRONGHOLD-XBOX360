// Xbox 360 bring-up and asset-presence probe for the Stronghold port.
// This is still a diagnostic title, not the playable game. It checks XEX/Xenos/XAM,
// XSDK's text renderer (including Cyrillic), and the expected Stronghold data layout.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <dirent.h>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/splash.h"
#include "xsdk/text.h"

enum {
    SPLASH_MS = 600,
    BUFFERS = 2,
    SWAP_INTERVAL = 1,
    BEGIN_TIMEOUT_MS = 5000,
    FENCE_TIMEOUT_MS = 1000,
    CLEAR_ARGB = 0xFF182030,
    TEXT_ARGB = 0xFFFFFFFF
};

typedef struct {
    bool root_found;
    bool mlb_found;
    bool tex_found;
    bool binks_found;
    uint32_t core_dirs_found;
    bool ready;
} AssetStatus;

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

static bool file_exists(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return false;
    (void)fclose(file);
    return true;
}

static bool directory_exists(const char *path)
{
    DIR *dir = opendir(path);
    if (dir == NULL)
        return false;
    (void)closedir(dir);
    return true;
}

static AssetStatus inspect_game_data(void)
{
    static const char *const required_dirs[] = {
        "gm", "gfx", "gfx8", "fx", "maps", "help"
    };
    AssetStatus result = { 0 };
    char path[96];

    result.root_found = directory_exists("game:/data");
    if (result.root_found) {
        result.mlb_found = file_exists("game:/data/stronghold.mlb");
        result.tex_found = file_exists("game:/data/sh.tex");

        for (size_t i = 0; i < sizeof(required_dirs) / sizeof(required_dirs[0]); ++i) {
            const int written = snprintf(path, sizeof(path), "game:/data/%s", required_dirs[i]);
            if (written > 0 && (size_t)written < sizeof(path) && directory_exists(path))
                ++result.core_dirs_found;
        }

        result.binks_found = directory_exists("game:/data/binks");
    }

    result.ready = result.root_found &&
                   result.mlb_found &&
                   result.tex_found &&
                   result.core_dirs_found == (uint32_t)(sizeof(required_dirs) / sizeof(required_dirs[0]));

    xsdk_log_write(
        "assets: data=%s, stronghold.mlb=%s, sh.tex=%s, core-folders=%u/6, binks=%s",
        result.root_found ? "found" : "missing",
        result.mlb_found ? "found" : "missing",
        result.tex_found ? "found" : "missing",
        (unsigned)result.core_dirs_found,
        result.binks_found ? "found (optional)" : "missing (optional)");

    return result;
}

static void build_overlay(char *buffer, size_t buffer_size, const AssetStatus *assets)
{
    (void)snprintf(
        buffer,
        buffer_size,
        "STRONGHOLD / XBOX 360\n"
        "NATIVE XEX2 - XENOS - XAM\n"
        "DATA: %s\n"
        "CORE FOLDERS: %u/6\n"
        "MLB: %s  SH.TEX: %s\n"
        "РУССКИЙ ТЕКСТ: ЖЯ\n"
        "LEFT STICK + RT: BACKGROUND\n"
        "BACK: EXIT TO AURORA",
        assets->ready ? "READY" : "NOT READY",
        (unsigned)assets->core_dirs_found,
        assets->mlb_found ? "OK" : "MISSING",
        assets->tex_found ? "OK" : "MISSING");
}

int main(void)
{
    xsdk_log_write("Stronghold Xbox 360 probe: this is a diagnostic title, not the game.");

    NTSTATUS status = xsdk_splash_show(SPLASH_MS);
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: splash returned 0x%08X", (unsigned)status);

    status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
        return 1;
    }

    status = xsdk_text_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_text_open failed: 0x%08X", (unsigned)status);
        (void)xsdk_gpu_close();
        return 1;
    }

    uint32_t width = 0;
    uint32_t height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("probe: xsdk_present_open failed: 0x%08X", (unsigned)status);
        xsdk_text_close();
        (void)xsdk_gpu_close();
        return 1;
    }

    const AssetStatus assets = inspect_game_data();
    char overlay[320];
    build_overlay(overlay, sizeof(overlay), &assets);

    xsdk_log_write(
        "probe: display=%ux%u; left stick=red/green, right trigger=blue, Back=exit",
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

        if (!running)
            break;

        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("probe: xsdk_present_begin failed: 0x%08X", (unsigned)status);
            break;
        }

        // Draw the overlay into the Xenos target before resolving the frame.
        // Keep all text in one colour per frame: the current SDK notes a multi-colour glyph issue.
        xsdk_gpu_set_target(width, height);
        xsdk_text_draw(32, 32, 2, TEXT_ARGB, overlay);
        xsdk_gpu_resolve(address, width, height, clear);
        xsdk_present_end();
    }

    xsdk_present_close();
    status = xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: final GPU fence wait failed: 0x%08X", (unsigned)status);
    xsdk_text_close();

    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: xsdk_gpu_close failed: 0x%08X", (unsigned)status);

    xsdk_log_write("probe: controller state %s; finished", input_seen ? "received" : "not received");
    return NT_SUCCESS(status) ? 0 : 1;
}
