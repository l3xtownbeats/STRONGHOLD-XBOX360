#ifndef STRONGHOLD_STANDALONE_MISSION_CATALOG_H
#define STRONGHOLD_STANDALONE_MISSION_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "localization.h"

enum {
    STRONGHOLD_STANDALONE_MISSION_COUNT = 25,
    STRONGHOLD_STANDALONE_MISSION_TEX_SECTION = 219
};

typedef struct {
    uint32_t title_record;
    uint16_t expected_map_side;
    const char *map_filename;
    const char *expected_sha256;
} StrongholdStandaloneMissionInfo;

/* Zero-based index into the 25-entry, source-audited standalone mission list. */
uint32_t stronghold_standalone_mission_count(void);

/* Returns the immutable ASCII MAP path, expected side and SHA-256 for index. */
bool stronghold_standalone_mission_get_info(
    uint32_t index,
    StrongholdStandaloneMissionInfo *info);

/* Resolve the localized Russian title from sh.tex section 219, record 1..25. */
bool stronghold_standalone_mission_get_title_utf8(
    const StrongholdLocalization *localization,
    uint32_t index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

#endif
