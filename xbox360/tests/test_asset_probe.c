#include "asset_probe.h"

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

    puts("PASS: MLB records and UTF-16LE Cyrillic; TEX offset table and UTF-16LE strings");
    return 0;
}
