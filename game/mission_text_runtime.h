#ifndef STRONGHOLD_MISSION_TEXT_RUNTIME_H
#define STRONGHOLD_MISSION_TEXT_RUNTIME_H

#include "mlb_reader.h"

typedef struct {
    uint8_t *owned_bytes;
    size_t byte_count;
    StrongholdMlbFile mlb;
    StrongholdMlbRecord *records;
    uint32_t cyrillic_records;
    uint32_t empty_records;
    uint32_t first_nonempty_record;
    bool has_nonempty_record;
    bool open;
} StrongholdMissionTextRuntime;

/* Takes ownership of bytes only on success; caller retains ownership on failure. */
bool stronghold_mission_text_open_owned(
    StrongholdMissionTextRuntime *runtime,
    uint8_t *bytes,
    size_t byte_count);
void stronghold_mission_text_close(StrongholdMissionTextRuntime *runtime);

uint32_t stronghold_mission_text_record_count(
    const StrongholdMissionTextRuntime *runtime);
uint32_t stronghold_mission_text_cyrillic_record_count(
    const StrongholdMissionTextRuntime *runtime);
uint32_t stronghold_mission_text_empty_record_count(
    const StrongholdMissionTextRuntime *runtime);
bool stronghold_mission_text_first_nonempty_record(
    const StrongholdMissionTextRuntime *runtime,
    uint32_t *record_index);
bool stronghold_mission_text_has_cyrillic(
    const StrongholdMissionTextRuntime *runtime,
    uint32_t record_index);
bool stronghold_mission_text_get_utf8(
    const StrongholdMissionTextRuntime *runtime,
    uint32_t record_index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

#endif
