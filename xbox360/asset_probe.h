#ifndef STRONGHOLD_ASSET_PROBE_H
#define STRONGHOLD_ASSET_PROBE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    STRONGHOLD_ASSET_PREVIEW_BYTES = 96
};

typedef struct {
    bool data_dir_found;
    bool mlb_found;
    bool mlb_valid;
    bool tex_found;
    bool tex_valid;
    bool binks_found;
    uint32_t core_dirs_found;
    uint32_t mlb_entries;
    uint32_t tex_sections;
    uint32_t tex_strings;
    uint32_t tex_cyrillic_strings;
    uint32_t tex_empty_strings;
    char mlb_preview[STRONGHOLD_ASSET_PREVIEW_BYTES];
    char tex_preview[STRONGHOLD_ASSET_PREVIEW_BYTES];
    bool ready;
} StrongholdAssetProbe;

StrongholdAssetProbe stronghold_asset_probe(void);

#endif
