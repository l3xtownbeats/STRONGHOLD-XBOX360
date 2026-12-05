#include "mission_text_runtime.h"

#include "text_encoding.h"

#include <stdlib.h>

bool stronghold_mission_text_open_owned(
    StrongholdMissionTextRuntime *runtime,
    uint8_t *bytes,
    size_t byte_count)
{
    if (runtime == NULL || bytes == NULL || byte_count == 0u ||
        runtime->open || runtime->owned_bytes != NULL ||
        runtime->records != NULL)
        return false;

    StrongholdMlbFile file = {0};
    if (stronghold_mlb_open(bytes, byte_count, &file) != STRONGHOLD_MLB_OK)
        return false;

#if SIZE_MAX <= UINT32_MAX
    /* Xenon has 32-bit size_t; keep this overflow guard there without a
       type-limits warning on 64-bit host builds where uint32_t always fits. */
    if ((size_t)file.record_count > SIZE_MAX / sizeof(StrongholdMlbRecord))
        return false;
#endif
    StrongholdMlbRecord *records = NULL;
    if (file.record_count != 0u) {
        records = (StrongholdMlbRecord *)calloc(
            (size_t)file.record_count, sizeof(*records));
        if (records == NULL)
            return false;
    }

    uint32_t cyrillic_records = 0u;
    uint32_t empty_records = 0u;
    uint32_t first_nonempty_record = 0u;
    bool has_nonempty_record = false;
    for (uint32_t index = 0u; index < file.record_count; ++index) {
        const uint8_t *text = NULL;
        if (!stronghold_mlb_get_record(&file, index, &records[index], &text)) {
            free(records);
            return false;
        }
        if (records[index].utf16_code_units == 0u) {
            ++empty_records;
        } else if (!has_nonempty_record) {
            first_nonempty_record = index;
            has_nonempty_record = true;
        }
        if (stronghold_utf16le_has_cyrillic(
                text, records[index].utf16_code_units))
            ++cyrillic_records;
    }

    runtime->owned_bytes = bytes;
    runtime->byte_count = byte_count;
    runtime->mlb = file;
    runtime->records = records;
    runtime->cyrillic_records = cyrillic_records;
    runtime->empty_records = empty_records;
    runtime->first_nonempty_record = first_nonempty_record;
    runtime->has_nonempty_record = has_nonempty_record;
    runtime->open = true;
    return true;
}

void stronghold_mission_text_close(StrongholdMissionTextRuntime *runtime)
{
    if (runtime == NULL)
        return;
    free(runtime->records);
    free(runtime->owned_bytes);
    *runtime = (StrongholdMissionTextRuntime){0};
}

uint32_t stronghold_mission_text_record_count(
    const StrongholdMissionTextRuntime *runtime)
{
    return runtime != NULL && runtime->open ? runtime->mlb.record_count : 0u;
}

uint32_t stronghold_mission_text_cyrillic_record_count(
    const StrongholdMissionTextRuntime *runtime)
{
    return runtime != NULL && runtime->open ? runtime->cyrillic_records : 0u;
}

uint32_t stronghold_mission_text_empty_record_count(
    const StrongholdMissionTextRuntime *runtime)
{
    return runtime != NULL && runtime->open ? runtime->empty_records : 0u;
}

bool stronghold_mission_text_first_nonempty_record(
    const StrongholdMissionTextRuntime *runtime,
    uint32_t *record_index)
{
    if (runtime == NULL || !runtime->open ||
        !runtime->has_nonempty_record || record_index == NULL)
        return false;
    *record_index = runtime->first_nonempty_record;
    return true;
}

bool stronghold_mission_text_has_cyrillic(
    const StrongholdMissionTextRuntime *runtime,
    uint32_t record_index)
{
    if (runtime == NULL || !runtime->open ||
        record_index >= runtime->mlb.record_count)
        return false;
    const StrongholdMlbRecord *record = &runtime->records[record_index];
    return stronghold_utf16le_has_cyrillic(
        runtime->owned_bytes + record->text_offset,
        record->utf16_code_units);
}

bool stronghold_mission_text_get_utf8(
    const StrongholdMissionTextRuntime *runtime,
    uint32_t record_index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (output != NULL && output_capacity != 0u)
        output[0] = '\0';
    if (runtime == NULL || !runtime->open ||
        record_index >= runtime->mlb.record_count ||
        output == NULL || output_capacity == 0u)
        return false;
    const StrongholdMlbRecord *record = &runtime->records[record_index];
    return stronghold_utf16le_to_utf8(
        runtime->owned_bytes + record->text_offset,
        record->utf16_code_units,
        output, output_capacity, written_bytes);
}
