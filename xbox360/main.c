// Xbox 360 bring-up and Stronghold asset-validation probe.
// This remains a diagnostic title, not a playable port of the original game.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "asset_probe.h"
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

static const char *asset_status(bool found, bool valid)
{
    if (!found)
        return "MISSING";
    return valid ? "VALID" : "INVALID";
}

static void build_overlay(char *buffer, size_t buffer_size, const StrongholdAssetProbe *assets)
{
    (void)snprintf(
        buffer,
        buffer_size,
        "STRONGHOLD / XBOX 360\n"
        "NATIVE XEX2 - XENOS - XAM\n"
        "DATA: %s  FOLDERS: %u/6\n"
        "MLB: %s  ENTRIES: %u\n"
        "MLB SAMPLE: %s\n"
        "TEX: %s  STRINGS: %u\n"
        "TEX SAMPLE: %s\n"
        "BINK FMV: %s (OPTIONAL)\n"
        "РУССКИЙ ТЕКСТ: ЖЯ\n"
        "BACK: EXIT TO AURORA",
        assets->ready ? "READY" : "NOT READY",
        (unsigned)assets->core_dirs_found,
        asset_status(assets->mlb_found, assets->mlb_valid),
        (unsigned)assets->mlb_entries,
        assets->mlb_preview[0] != '\0' ? assets->mlb_preview : "(no text)",
        asset_status(assets->tex_found, assets->tex_valid),
        (unsigned)assets->tex_strings,
        assets->tex_preview[0] != '\0' ? assets->tex_preview : "(no text)",
        assets->binks_found ? "FOUND" : "MISSING");
}

int main(void)
{
    xsdk_log_write("Stronghold Xbox 360 probe: asset parsers are endian-safe; this is not the game.");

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

    const StrongholdAssetProbe assets = stronghold_asset_probe();
    char overlay[768];
    build_overlay(overlay, sizeof(overlay), &assets);

    xsdk_log_write(
        "assets: data=%s core-folders=%u/6 binks=%s",
        assets.data_dir_found ? "found" : "missing",
        (unsigned)assets.core_dirs_found,
        assets.binks_found ? "found (optional)" : "missing (optional)");
    xsdk_log_write(
        "assets: stronghold.mlb=%s entries=%u sample=%s",
        asset_status(assets.mlb_found, assets.mlb_valid),
        (unsigned)assets.mlb_entries,
        assets.mlb_preview[0] != '\0' ? assets.mlb_preview : "(none)");
    xsdk_log_write(
        "assets: sh.tex=%s sections=%u strings=%u sample=%s",
        asset_status(assets.tex_found, assets.tex_valid),
        (unsigned)assets.tex_sections,
        (unsigned)assets.tex_strings,
        assets.tex_preview[0] != '\0' ? assets.tex_preview : "(none)");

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

        // Draw one colour of text per frame; the SDK currently documents a multi-colour glyph issue.
        xsdk_gpu_set_target(width, height);
        xsdk_text_draw(32, 32, 2, TEXT_ARGB, overlay);
        xsdk_gpu_resolve(address, width, height, clear);
        xsdk_present_end();
    }

    xsdk_present_close();
    const NTSTATUS fence_status = xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
    if (!NT_SUCCESS(fence_status))
        xsdk_log_write("probe: final GPU fence wait failed: 0x%08X", (unsigned)fence_status);
    xsdk_text_close();

    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status))
        xsdk_log_write("probe: xsdk_gpu_close failed: 0x%08X", (unsigned)status);

    xsdk_log_write("probe: controller state %s; finished", input_seen ? "received" : "not received");
    return NT_SUCCESS(fence_status) && NT_SUCCESS(status) ? 0 : 1;
}
