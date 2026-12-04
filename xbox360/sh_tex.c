#include "sh_tex.h"

#include <stdlib.h>
#include <string.h>

static uint16_t read_u16_le(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8));
}

static uint32_t read_u32_le(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
}

static bool scan_string(
    const uint8_t *file_data,
    size_t file_size,
    size_t start,
    size_t section_end,
    uint32_t *code_units,
    size_t *next_offset)
{
    if (file_data == NULL || start > file_size || section_end > file_size ||
        start >= section_end || code_units == NULL || next_offset == NULL)
        return false;

    size_t cursor = start;
    uint32_t units = 0u;
    bool terminated = false;
    while (cursor <= section_end && section_end - cursor >= 2u) {
        const uint16_t value = read_u16_le(file_data + cursor);
        cursor += 2u;
        if (value == 0u) {
            terminated = true;
            break;
        }
        if (units == UINT32_MAX)
            return false;
        ++units;
    }
    if (!terminated)
        return false;

    /* The original format advances four bytes per record after its string. */
    if ((size_t)units > (SIZE_MAX - start - 4u) / 2u)
        return false;
    const size_t next = start + (size_t)units * 2u + 4u;
    if (next <= start || next > file_size)
        return false;

    *code_units = units;
    *next_offset = next;
    return true;
}

static bool scan_section(
    const uint8_t *file_data,
    size_t file_size,
    size_t section_start,
    size_t raw_end,
    uint32_t *string_offsets,
    size_t offset_capacity,
    uint32_t *count_out,
    uint32_t *nonempty_out)
{
    if (count_out == NULL || nonempty_out == NULL ||
        section_start > raw_end || raw_end > file_size)
        return false;

    uint32_t count = 0u;
    uint32_t nonempty = 0u;
    size_t cursor = section_start;
    const size_t section_limit = raw_end >= 9u ? raw_end - 9u : 0u;

    while (cursor < section_limit) {
        uint32_t units = 0u;
        size_t next = 0u;
        if (!scan_string(file_data, file_size, cursor, raw_end, &units, &next))
            return false;
        if (string_offsets != NULL) {
            if ((size_t)count >= offset_capacity)
                return false;
            string_offsets[count] = (uint32_t)cursor;
        }
        if (count == UINT32_MAX)
            return false;
        ++count;
        if (units != 0u)
            ++nonempty;
        cursor = next;
    }

    *count_out = count;
    *nonempty_out = nonempty;
    return true;
}

bool stronghold_sh_tex_init(
    StrongholdShTex *table, const uint8_t *file_data, size_t file_size)
{
    if (table == NULL)
        return false;
    *table = (StrongholdShTex){ 0 };

    if (file_data == NULL || file_size < STRONGHOLD_SH_TEX_HEADER_BYTES ||
        file_size > STRONGHOLD_SH_TEX_MAX_FILE_BYTES)
        return false;

    for (uint32_t i = 0u; i < STRONGHOLD_SH_TEX_OFFSET_COUNT; ++i) {
        const uint32_t offset = read_u32_le(file_data + (size_t)i * 4u);
        if ((i == 0u && offset != 0u) ||
            (i != 0u && offset < table->section_offsets[i - 1u]))
            return false;
        const uint64_t absolute = (uint64_t)STRONGHOLD_SH_TEX_HEADER_BYTES +
                                 (uint64_t)offset * 2u;
        if (absolute > file_size)
            return false;
        table->section_offsets[i] = offset;
    }

    uint64_t total = 0u;
    uint64_t nonempty_total = 0u;
    for (uint32_t section = 0u; section < STRONGHOLD_SH_TEX_SECTION_COUNT; ++section) {
        const uint64_t start64 = (uint64_t)STRONGHOLD_SH_TEX_HEADER_BYTES +
                                 (uint64_t)table->section_offsets[section] * 2u;
        const uint64_t end64 = section + 1u < STRONGHOLD_SH_TEX_SECTION_COUNT
            ? (uint64_t)STRONGHOLD_SH_TEX_HEADER_BYTES +
              (uint64_t)table->section_offsets[section + 1u] * 2u
            : (uint64_t)file_size;
        if (start64 > end64 || end64 > file_size ||
            start64 > SIZE_MAX || end64 > SIZE_MAX)
            return false;

        uint32_t section_count = 0u;
        uint32_t section_nonempty = 0u;
        if (!scan_section(file_data, file_size, (size_t)start64, (size_t)end64,
                          NULL, 0u, &section_count, &section_nonempty))
            return false;
        table->section_first_string[section] = (uint32_t)total;
        table->section_string_count[section] = section_count;
        total += section_count;
        nonempty_total += section_nonempty;
        if (total > UINT32_MAX || nonempty_total > UINT32_MAX)
            return false;
    }

    if (total == 0u || total > SIZE_MAX / sizeof(*table->string_offsets))
        return false;
    uint32_t *offsets = (uint32_t *)malloc((size_t)total * sizeof(*offsets));
    if (offsets == NULL)
        return false;

    size_t output_index = 0u;
    for (uint32_t section = 0u; section < STRONGHOLD_SH_TEX_SECTION_COUNT; ++section) {
        const uint64_t start64 = (uint64_t)STRONGHOLD_SH_TEX_HEADER_BYTES +
                                 (uint64_t)table->section_offsets[section] * 2u;
        const uint64_t end64 = section + 1u < STRONGHOLD_SH_TEX_SECTION_COUNT
            ? (uint64_t)STRONGHOLD_SH_TEX_HEADER_BYTES +
              (uint64_t)table->section_offsets[section + 1u] * 2u
            : (uint64_t)file_size;
        uint32_t written = 0u;
        uint32_t ignored_nonempty = 0u;
        if (!scan_section(file_data, file_size, (size_t)start64, (size_t)end64,
                          offsets + output_index,
                          (size_t)table->section_string_count[section],
                          &written, &ignored_nonempty) ||
            written != table->section_string_count[section]) {
            free(offsets);
            *table = (StrongholdShTex){ 0 };
            return false;
        }
        output_index += written;
    }

    table->file_data = file_data;
    table->file_size = file_size;
    table->string_offsets = offsets;
    table->total_string_count = (uint32_t)total;
    table->nonempty_string_count = (uint32_t)nonempty_total;
    return true;
}

void stronghold_sh_tex_destroy(StrongholdShTex *table)
{
    if (table == NULL)
        return;
    free(table->string_offsets);
    *table = (StrongholdShTex){ 0 };
}

static bool append_utf8(char *output, size_t capacity, size_t *used,
                        uint32_t codepoint)
{
    uint8_t bytes[4];
    size_t count = 0u;
    if (codepoint <= 0x7Fu) {
        bytes[0] = (uint8_t)codepoint;
        count = 1u;
    } else if (codepoint <= 0x7FFu) {
        bytes[0] = (uint8_t)(0xC0u | (codepoint >> 6));
        bytes[1] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 2u;
    } else if (codepoint <= 0xFFFFu) {
        bytes[0] = (uint8_t)(0xE0u | (codepoint >> 12));
        bytes[1] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[2] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 3u;
    } else if (codepoint <= 0x10FFFFu) {
        bytes[0] = (uint8_t)(0xF0u | (codepoint >> 18));
        bytes[1] = (uint8_t)(0x80u | ((codepoint >> 12) & 0x3Fu));
        bytes[2] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[3] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 4u;
    } else {
        return false;
    }

    if (*used >= capacity || count >= capacity - *used)
        return false;
    memcpy(output + *used, bytes, count);
    *used += count;
    output[*used] = '\0';
    return true;
}

bool stronghold_sh_tex_get_utf8(
    const StrongholdShTex *table,
    uint32_t section,
    uint32_t index,
    char *output,
    size_t output_capacity,
    uint32_t *codepoints_out)
{
    if (codepoints_out != NULL)
        *codepoints_out = 0u;
    if (output_capacity != 0u && output != NULL)
        output[0] = '\0';
    if (table == NULL || table->file_data == NULL || table->string_offsets == NULL ||
        output == NULL || output_capacity == 0u ||
        section >= STRONGHOLD_SH_TEX_SECTION_COUNT ||
        index >= table->section_string_count[section])
        return false;

    const uint32_t global_index = table->section_first_string[section] + index;
    if (global_index >= table->total_string_count)
        return false;
    size_t cursor = table->string_offsets[global_index];
    size_t used = 0u;
    uint32_t codepoints = 0u;
    bool terminated = false;

    while (cursor <= table->file_size && table->file_size - cursor >= 2u) {
        const uint16_t first = read_u16_le(table->file_data + cursor);
        cursor += 2u;
        if (first == 0u) {
            terminated = true;
            break;
        }

        uint32_t codepoint = first;
        if (first >= 0xD800u && first <= 0xDBFFu) {
            if (cursor <= table->file_size && table->file_size - cursor >= 2u) {
                const uint16_t second = read_u16_le(table->file_data + cursor);
                if (second >= 0xDC00u && second <= 0xDFFFu) {
                    cursor += 2u;
                    codepoint = 0x10000u +
                        (((uint32_t)first - 0xD800u) << 10) +
                        ((uint32_t)second - 0xDC00u);
                } else {
                    codepoint = 0xFFFDu;
                }
            } else {
                codepoint = 0xFFFDu;
            }
        } else if (first >= 0xDC00u && first <= 0xDFFFu) {
            codepoint = 0xFFFDu;
        }

        if (!append_utf8(output, output_capacity, &used, codepoint)) {
            output[0] = '\0';
            return false;
        }
        if (codepoints == UINT32_MAX) {
            output[0] = '\0';
            return false;
        }
        ++codepoints;
    }

    if (!terminated) {
        output[0] = '\0';
        return false;
    }
    if (codepoints_out != NULL)
        *codepoints_out = codepoints;
    return true;
}
