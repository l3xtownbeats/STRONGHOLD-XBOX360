#include "locale_runtime.h"

#include <stdlib.h>
#include <string.h>

bool stronghold_locale_open_owned(
    StrongholdLocaleRuntime *runtime, uint8_t *bytes, size_t byte_count)
{
    if (runtime == NULL || bytes == NULL || byte_count == 0u ||
        runtime->open || runtime->owned_bytes != NULL)
        return false;

    StrongholdTexFile file = {0};
    if (stronghold_tex_open(bytes, byte_count, &file) != STRONGHOLD_TEX_OK)
        return false;

    uint32_t cyrillic_records = 0u;
    uint32_t empty_records = 0u;
    for (uint16_t section = 0u;
         section < STRONGHOLD_TEX_FILE_SECTION_COUNT;
         ++section) {
        for (uint32_t index = 0u;
             index < file.sections[section].record_count;
             ++index) {
            StrongholdTexRecord record = {0};
            const uint8_t *text = NULL;
            if (!stronghold_tex_get_record(
                    &file, section, index, &record, &text)) {
                stronghold_tex_close(&file);
                return false;
            }
            if (record.code_units == 0u)
                ++empty_records;
            if (stronghold_tex_record_has_cyrillic(&file, &record, text))
                ++cyrillic_records;
        }
    }

    runtime->owned_bytes = bytes;
    runtime->byte_count = byte_count;
    runtime->tex = file;
    runtime->cyrillic_records = cyrillic_records;
    runtime->empty_records = empty_records;
    runtime->open = true;
    return true;
}

void stronghold_locale_close(StrongholdLocaleRuntime *runtime)
{
    if (runtime == NULL)
        return;
    stronghold_tex_close(&runtime->tex);
    free(runtime->owned_bytes);
    *runtime = (StrongholdLocaleRuntime){0};
}

uint32_t stronghold_locale_record_count(const StrongholdLocaleRuntime *runtime)
{
    return runtime != NULL && runtime->open ? runtime->tex.record_count : 0u;
}

uint32_t stronghold_locale_cyrillic_record_count(const StrongholdLocaleRuntime *runtime)
{
    return runtime != NULL && runtime->open ? runtime->cyrillic_records : 0u;
}

uint32_t stronghold_locale_empty_record_count(const StrongholdLocaleRuntime *runtime)
{
    return runtime != NULL && runtime->open ? runtime->empty_records : 0u;
}

uint32_t stronghold_locale_section_record_count(
    const StrongholdLocaleRuntime *runtime, uint16_t section)
{
    if (runtime == NULL || !runtime->open ||
        section >= STRONGHOLD_TEX_FILE_SECTION_COUNT)
        return 0u;
    return runtime->tex.sections[section].record_count;
}

bool stronghold_locale_get_utf8(
    const StrongholdLocaleRuntime *runtime,
    uint16_t section,
    uint32_t index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (output != NULL && output_capacity != 0u)
        output[0] = '\0';
    if (runtime == NULL || !runtime->open || output == NULL ||
        output_capacity == 0u)
        return false;
    StrongholdTexRecord record = {0};
    const uint8_t *text = NULL;
    if (!stronghold_tex_get_record(
            &runtime->tex, section, index, &record, &text))
        return false;
    return stronghold_tex_record_to_utf8(
        &runtime->tex, &record, text, output, output_capacity, written_bytes);
}

bool stronghold_locale_has_cyrillic(
    const StrongholdLocaleRuntime *runtime,
    uint16_t section,
    uint32_t index)
{
    if (runtime == NULL || !runtime->open)
        return false;
    StrongholdTexRecord record = {0};
    const uint8_t *text = NULL;
    return stronghold_tex_get_record(
               &runtime->tex, section, index, &record, &text) &&
           stronghold_tex_record_has_cyrillic(&runtime->tex, &record, text);
}
