#ifndef STRONGHOLD_LOCALIZATION_RUNTIME_H
#define STRONGHOLD_LOCALIZATION_RUNTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../game/localization.h"

typedef struct {
    uint8_t *tex_bytes;
    size_t tex_byte_count;
    uint8_t *mlb_bytes;
    size_t mlb_byte_count;
    StrongholdLocalization localization;
    StrongholdLocalizationAudit audit;
    bool ready;
} StrongholdRuntimeLocalization;

/* Loads the user-owned Russian sh.tex and stronghold.mlb from game:/data. */
bool stronghold_runtime_localization_open(
    StrongholdRuntimeLocalization *runtime);

void stronghold_runtime_localization_close(
    StrongholdRuntimeLocalization *runtime);

#endif
