#include "asset_probe.h"
#include "tgx_decode.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static bool write_u16_le(FILE *file, uint16_t value)
{
    return fputc((int)(value & 0xFFu), file) != EOF &&
           fputc((int)((value >> 8) & 0xFFu), file) != EOF;
}

static bool write_u32_le(FILE *file, uint32_t value)
{
    return write_u16_le(file, (uint16_t)(value & 0xFFFFu)) &&
           write_u16_le(file, (uint16_t)(value >> 16));
}

static bool make_directory(const char *path)
{
    return mkdir(path, 0777) == 0;
}

static bool write_mlb(void)
{
    static const uint16_t sample[] = {
        0x041F, 0x0440, 0x0438, 0x0432, 0x0435, 0x0442,
        0x0020, 0x043C, 0x0438, 0x0440
    };
    FILE *file = fopen("game:/data/stronghold.mlb", "wb");
    if (file == NULL)
        return false;

    bool ok = write_u16_le(file, 1);
    for (unsigned i = 0; ok && i < 3; ++i)
        ok = write_u32_le(file, 0);
    ok = ok && write_u16_le(file, 0);
    ok = ok && write_u32_le(file, (uint32_t)(sizeof(sample) / sizeof(sample[0])));
    for (size_t i = 0; ok && i < sizeof(sample) / sizeof(sample[0]); ++i)
        ok = write_u16_le(file, sample[i]);

    if (fclose(file) != 0)
        ok = false;
    return ok;
}

static bool write_tex(void)
{
    static const char sample[] = "MAIN MENU";
    FILE *file = fopen("game:/data/sh.tex", "wb");
    if (file == NULL)
        return false;

    bool ok = true;
    for (unsigned i = 0; ok && i < 250; ++i)
        ok = write_u32_le(file, i == 0 ? 0u : 11u);

    for (size_t i = 0; ok && i < sizeof(sample) - 1; ++i)
        ok = write_u16_le(file, (uint8_t)sample[i]);
    ok = ok && write_u16_le(file, 0);
    ok = ok && write_u16_le(file, 0);

    if (fclose(file) != 0)
        ok = false;
    return ok;
}


static bool test_tgx_decoder(void)
{
    // 4x2 TGX: two literal pixels, two repeated pixels, then a line break;
    // second row: one transparent pixel followed by three literal pixels.
    static const uint8_t file_data[] = {
        4, 0, 0, 0, 2, 0, 0, 0,
        0x01, 0x00, 0x7C, 0xE0, 0x03,
        0x41, 0x1F, 0x00,
        0x80,
        0x20,
        0x02, 0xFF, 0x7F, 0x00, 0x00, 0x00, 0x7C
    };
    static const uint8_t expected[] = {
        248, 0, 0, 255,       0, 248, 0, 255,
        0, 0, 248, 255,       0, 0, 248, 255,
        0, 0, 0, 0,           248, 248, 248, 255,
        0, 0, 0, 255,         248, 0, 0, 255
    };
    uint8_t rgba[sizeof(expected)];
    uint32_t width = 0;
    uint32_t height = 0;

    if (!stronghold_tgx_decode_file(
            file_data, sizeof(file_data), NULL, 0,
            &width, &height, rgba, sizeof(rgba)))
        return false;
    if (width != 4 || height != 2 || memcmp(rgba, expected, sizeof(expected)) != 0)
        return false;

    // Palette mode uses the selected 256-entry bank and one-byte indices.
    uint16_t palette[10 * 256] = { 0 };
    palette[2 * 256 + 7] = 0x7C00;
    palette[2 * 256 + 8] = 0x03E0;
    static const uint8_t paletted[] = { 0x01, 7, 8, 0x40, 7 };
    static const uint8_t palette_expected[] = {
        248, 0, 0, 255, 0, 248, 0, 255, 248, 0, 0, 255
    };
    uint8_t palette_rgba[sizeof(palette_expected)];

    if (!stronghold_tgx_decode_rle(
            paletted, sizeof(paletted), 3, 1, palette, 2,
            palette_rgba, sizeof(palette_rgba)))
        return false;
    if (memcmp(palette_rgba, palette_expected, sizeof(palette_expected)) != 0)
        return false;

    // Malformed tokens, truncated colour words and overlong runs must fail closed.
    static const uint8_t bad_flag[] = { 0x60 };
    static const uint8_t truncated_pixel[] = { 0x00, 0x7C };
    static const uint8_t overlong_run[] = { 0x01, 0x00, 0x7C, 0x00, 0x7C };
    if (stronghold_tgx_decode_rle(bad_flag, sizeof(bad_flag), 1, 1, NULL, 0, rgba, sizeof(rgba)))
        return false;
    if (stronghold_tgx_decode_rle(truncated_pixel, sizeof(truncated_pixel), 1, 1, NULL, 0, rgba, sizeof(rgba)))
        return false;
    if (stronghold_tgx_decode_rle(overlong_run, sizeof(overlong_run), 1, 1, NULL, 0, rgba, sizeof(rgba)))
        return false;

    return true;
}

int main(void)
{
    static const char *const dirs[] = {
        "gm", "gfx", "gfx8", "fx", "maps", "help"
    };

    if (!make_directory("game:") || !make_directory("game:/data")) {
        fputs("FAIL: cannot create fixture directory tree\n", stderr);
        return 1;
    }

    char path[96];
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); ++i) {
        (void)snprintf(path, sizeof(path), "game:/data/%s", dirs[i]);
        if (!make_directory(path)) {
            fprintf(stderr, "FAIL: cannot create %s\n", path);
            return 1;
        }
    }

    if (!write_mlb() || !write_tex()) {
        fputs("FAIL: cannot write synthetic MLB/TEX fixtures\n", stderr);
        return 1;
    }

    const StrongholdAssetProbe probe = stronghold_asset_probe();
    const bool pass =
        probe.data_dir_found &&
        probe.ready &&
        probe.core_dirs_found == 6 &&
        probe.mlb_found && probe.mlb_valid &&
        probe.mlb_entries == 1 &&
        strcmp(probe.mlb_preview, "Привет мир") == 0 &&
        probe.tex_found && probe.tex_valid &&
        probe.tex_sections == 249 &&
        probe.tex_strings == 1 &&
        strcmp(probe.tex_preview, "MAIN MENU") == 0;

    if (!pass) {
        fprintf(stderr,
                "FAIL: data=%d ready=%d dirs=%u mlb=%d/%d entries=%u sample='%s' "
                "tex=%d/%d sections=%u strings=%u sample='%s'\n",
                probe.data_dir_found, probe.ready, (unsigned)probe.core_dirs_found,
                probe.mlb_found, probe.mlb_valid, (unsigned)probe.mlb_entries,
                probe.mlb_preview, probe.tex_found, probe.tex_valid,
                (unsigned)probe.tex_sections, (unsigned)probe.tex_strings,
                probe.tex_preview);
        return 1;
    }

    if (!test_tgx_decoder()) {
        fputs("FAIL: TGX little-endian header, RLE, palette, or bounds validation\n", stderr);
        return 1;
    }

    puts("PASS: MLB/TEX UTF-16LE parsing and TGX RLE decoding, palette mode, and bounds checks");
    return 0;
}
