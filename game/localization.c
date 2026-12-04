#include "localization.h"

#include <string.h>

static bool is_cyrillic(uint32_t codepoint)
{
    return (codepoint >= 0x0400u && codepoint <= 0x052Fu) ||
           (codepoint >= 0xA640u && codepoint <= 0xA69Fu);
}

static bool append_utf8(
    char *output, size_t capacity, size_t *used, uint32_t codepoint)
{
    uint8_t encoded[4];
    size_t count = 0u;

    if (codepoint <= 0x7Fu) {
        encoded[0] = (uint8_t)codepoint;
        count = 1u;
    } else if (codepoint <= 0x7FFu) {
        encoded[0] = (uint8_t)(0xC0u | (codepoint >> 6));
        encoded[1] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 2u;
    } else if (codepoint <= 0xFFFFu) {
        if (codepoint >= 0xD800u && codepoint <= 0xDFFFu)
            return false;
        encoded[0] = (uint8_t)(0xE0u | (codepoint >> 12));
        encoded[1] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        encoded[2] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 3u;
    } else if (codepoint <= 0x10FFFFu) {
        encoded[0] = (uint8_t)(0xF0u | (codepoint >> 18));
        encoded[1] = (uint8_t)(0x80u | ((codepoint >> 12) & 0x3Fu));
        encoded[2] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        encoded[3] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 4u;
    } else {
        return false;
    }

    if (*used > capacity || count >= capacity - *used)
        return false;
    memcpy(output + *used, encoded, count);
    *used += count;
    output[*used] = '\0';
    return true;
}

static uint16_t read_u16_le(const uint8_t *bytes)
{
    return (uint16_t)((uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8));
}

static bool mlb_record_to_utf8(
    const StrongholdMlbRecord *record,
    const uint8_t *text_le,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (record == NULL || text_le == NULL || output == NULL ||
        output_capacity == 0u)
        return false;

    output[0] = '\0';
    size_t used = 0u;
    for (uint32_t i = 0u; i < record->utf16_code_units; ++i) {
        const uint16_t first = read_u16_le(text_le + (size_t)i * 2u);
        uint32_t codepoint = first;
        if (first >= 0xD800u && first <= 0xDBFFu) {
            if (i + 1u >= record->utf16_code_units)
                return false;
            const uint16_t second =
                read_u16_le(text_le + (size_t)(i + 1u) * 2u);
            if (second < 0xDC00u || second > 0xDFFFu)
                return false;
            codepoint = 0x10000u +
                (((uint32_t)first - 0xD800u) << 10) +
                ((uint32_t)second - 0xDC00u);
            ++i;
        } else if (first >= 0xDC00u && first <= 0xDFFFu) {
            return false;
        }

        if (!append_utf8(output, output_capacity, &used, codepoint))
            return false;
    }

    if (written_bytes != NULL)
        *written_bytes = used;
    return true;
}

static bool mlb_record_has_cyrillic(
    const StrongholdMlbRecord *record, const uint8_t *text_le)
{
    if (record == NULL || text_le == NULL)
        return false;
    for (uint32_t i = 0u; i < record->utf16_code_units; ++i) {
        const uint16_t first = read_u16_le(text_le + (size_t)i * 2u);
        uint32_t codepoint = first;
        if (first >= 0xD800u && first <= 0xDBFFu) {
            if (i + 1u >= record->utf16_code_units)
                return false;
            const uint16_t second =
                read_u16_le(text_le + (size_t)(i + 1u) * 2u);
            if (second < 0xDC00u || second > 0xDFFFu)
                return false;
            codepoint = 0x10000u +
                (((uint32_t)first - 0xD800u) << 10) +
                ((uint32_t)second - 0xDC00u);
            ++i;
        }
        if (is_cyrillic(codepoint))
            return true;
    }
    return false;
}

StrongholdLocalizationStatus stronghold_localization_open(
    const uint8_t *tex_bytes,
    size_t tex_byte_count,
    const uint8_t *mlb_bytes,
    size_t mlb_byte_count,
    StrongholdLocalization *localization)
{
    if (localization == NULL ||
        (tex_bytes == NULL && tex_byte_count != 0u) ||
        (mlb_bytes == NULL && mlb_byte_count != 0u) ||
        (tex_bytes == NULL && mlb_bytes == NULL))
        return STRONGHOLD_LOCALIZATION_INVALID_ARGUMENT;

    *localization = (StrongholdLocalization){0};
    if (tex_bytes != NULL) {
        const StrongholdTexStatus status =
            stronghold_tex_open(tex_bytes, tex_byte_count, &localization->tex);
        if (status != STRONGHOLD_TEX_OK) {
            stronghold_localization_close(localization);
            return STRONGHOLD_LOCALIZATION_TEX_INVALID;
        }
        localization->tex_bytes = tex_bytes;
        localization->tex_byte_count = tex_byte_count;
        localization->has_tex = true;
    }

    if (mlb_bytes != NULL) {
        const StrongholdMlbStatus status =
            stronghold_mlb_open(mlb_bytes, mlb_byte_count, &localization->mlb);
        if (status != STRONGHOLD_MLB_OK) {
            stronghold_localization_close(localization);
            return STRONGHOLD_LOCALIZATION_MLB_INVALID;
        }
        localization->mlb_bytes = mlb_bytes;
        localization->mlb_byte_count = mlb_byte_count;
        localization->has_mlb = true;
    }
    return STRONGHOLD_LOCALIZATION_OK;
}

void stronghold_localization_close(StrongholdLocalization *localization)
{
    if (localization == NULL)
        return;
    if (localization->has_tex)
        stronghold_tex_close(&localization->tex);
    *localization = (StrongholdLocalization){0};
}

bool stronghold_localization_get_tex_utf8(
    const StrongholdLocalization *localization,
    uint16_t section,
    uint32_t index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (localization == NULL || !localization->has_tex ||
        output == NULL || output_capacity == 0u)
        return false;

    StrongholdTexRecord record = {0};
    const uint8_t *text_utf16le = NULL;
    if (!stronghold_tex_get_record(
            &localization->tex, section, index, &record, &text_utf16le))
        return false;
    return stronghold_tex_record_to_utf8(
        &record, text_utf16le, output, output_capacity, written_bytes);
}

bool stronghold_localization_get_first_russian_tex_utf8(
    const StrongholdLocalization *localization,
    uint16_t section,
    char *output,
    size_t output_capacity,
    size_t *record_index)
{
    if (record_index != NULL)
        *record_index = 0u;
    if (localization == NULL || !localization->has_tex ||
        output == NULL || output_capacity == 0u ||
        section >= STRONGHOLD_TEX_FILE_SECTION_COUNT)
        return false;

    const StrongholdTexSectionRange range =
        localization->tex.sections[section];
    for (uint32_t index = 0u; index < range.record_count; ++index) {
        StrongholdTexRecord record = {0};
        const uint8_t *text_utf16le = NULL;
        if (!stronghold_tex_get_record(
                &localization->tex, section, index, &record, &text_utf16le))
            return false;
        if (record.code_units == 0u ||
            !stronghold_tex_record_has_cyrillic(&record, text_utf16le))
            continue;
        /*
         * A section may start with a long paragraph. Skip a record that does
         * not fit the caller's preview buffer and continue to the next
         * candidate; full lookups remain strict and never truncate UTF-8.
         */
        if (!stronghold_tex_record_to_utf8(
                &record, text_utf16le, output, output_capacity, NULL))
            continue;
        if (record_index != NULL)
            *record_index = index;
        return true;
    }
    output[0] = '\0';
    return false;
}

bool stronghold_localization_find_russian_tex_utf8(
    const StrongholdLocalization *localization,
    uint16_t section,
    uint32_t start_index,
    int32_t direction,
    char *output,
    size_t output_capacity,
    uint32_t *record_index)
{
    if (record_index != NULL)
        *record_index = 0u;
    if (localization == NULL || !localization->has_tex ||
        output == NULL || output_capacity == 0u ||
        section >= STRONGHOLD_TEX_FILE_SECTION_COUNT ||
        (direction != 1 && direction != -1))
        return false;

    const StrongholdTexSectionRange range =
        localization->tex.sections[section];
    if (range.record_count == 0u) {
        output[0] = '\0';
        return false;
    }

    start_index %= range.record_count;
    for (uint32_t step = 0u; step < range.record_count; ++step) {
        uint32_t candidate = 0u;
        if (direction > 0) {
            candidate = start_index + step;
            if (candidate >= range.record_count)
                candidate -= range.record_count;
        } else if (start_index >= step) {
            candidate = start_index - step;
        } else {
            candidate = range.record_count - (step - start_index);
        }

        StrongholdTexRecord record = {0};
        const uint8_t *text_utf16le = NULL;
        if (!stronghold_tex_get_record(
                &localization->tex, section, candidate,
                &record, &text_utf16le))
            return false;
        if (record.code_units == 0u ||
            !stronghold_tex_record_has_cyrillic(&record, text_utf16le))
            continue;

        /*
         * The converter writes only complete UTF-8 code points and always
         * leaves a NUL-terminated prefix when capacity is exhausted. Accept
         * that preview instead of hiding long mission briefings from the
         * diagnostic browser. Exact/full retrieval remains available through
         * stronghold_localization_get_tex_utf8().
         */
        const bool complete = stronghold_tex_record_to_utf8(
            &record, text_utf16le, output, output_capacity, NULL);
        if (!complete && output[0] == '\0')
            continue;
        if (record_index != NULL)
            *record_index = candidate;
        return true;
    }

    output[0] = '\0';
    return false;
}

bool stronghold_localization_get_mlb_utf8(
    const StrongholdLocalization *localization,
    uint32_t record_index,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (localization == NULL || !localization->has_mlb ||
        output == NULL || output_capacity == 0u)
        return false;

    StrongholdMlbRecord record = {0};
    const uint8_t *text_le = NULL;
    if (!stronghold_mlb_get_record(
            &localization->mlb, record_index, &record, &text_le))
        return false;
    return mlb_record_to_utf8(
        &record, text_le, output, output_capacity, written_bytes);
}

bool stronghold_localization_get_first_russian_mlb_utf8(
    const StrongholdLocalization *localization,
    char *output,
    size_t output_capacity,
    uint32_t *record_index)
{
    if (record_index != NULL)
        *record_index = 0u;
    if (localization == NULL || !localization->has_mlb ||
        output == NULL || output_capacity == 0u)
        return false;

    for (uint32_t index = 0u;
         index < localization->mlb.record_count;
         ++index) {
        StrongholdMlbRecord record = {0};
        const uint8_t *text_le = NULL;
        if (!stronghold_mlb_get_record(
                &localization->mlb, index, &record, &text_le))
            return false;
        if (record.utf16_code_units == 0u ||
            !mlb_record_has_cyrillic(&record, text_le))
            continue;

        /*
         * Keep long briefings visible as a NUL-terminated UTF-8-safe preview.
         * Full retrieval remains strict through get_mlb_utf8().
         */
        const bool complete = mlb_record_to_utf8(
            &record, text_le, output, output_capacity, NULL);
        if (!complete && output[0] == '\0')
            continue;
        if (record_index != NULL)
            *record_index = index;
        return true;
    }

    output[0] = '\0';
    return false;
}

bool stronghold_localization_find_russian_mlb_utf8(
    const StrongholdLocalization *localization,
    uint32_t start_index,
    int32_t direction,
    char *output,
    size_t output_capacity,
    uint32_t *record_index)
{
    if (record_index != NULL)
        *record_index = 0u;
    if (localization == NULL || !localization->has_mlb ||
        output == NULL || output_capacity == 0u ||
        (direction != 1 && direction != -1))
        return false;

    const uint32_t count = localization->mlb.record_count;
    if (count == 0u) {
        output[0] = '\0';
        return false;
    }
    start_index %= count;

    for (uint32_t step = 0u; step < count; ++step) {
        uint32_t candidate = 0u;
        if (direction > 0) {
            candidate = start_index + step;
            if (candidate >= count)
                candidate -= count;
        } else if (start_index >= step) {
            candidate = start_index - step;
        } else {
            candidate = count - (step - start_index);
        }

        StrongholdMlbRecord record = {0};
        const uint8_t *text_le = NULL;
        if (!stronghold_mlb_get_record(
                &localization->mlb, candidate, &record, &text_le))
            return false;
        if (record.utf16_code_units == 0u ||
            !mlb_record_has_cyrillic(&record, text_le))
            continue;

        const bool complete = mlb_record_to_utf8(
            &record, text_le, output, output_capacity, NULL);
        if (!complete && output[0] == '\0')
            continue;
        if (record_index != NULL)
            *record_index = candidate;
        return true;
    }

    output[0] = '\0';
    return false;
}

bool stronghold_localization_audit(
    const StrongholdLocalization *localization,
    StrongholdLocalizationAudit *audit)
{
    if (localization == NULL || audit == NULL ||
        (!localization->has_tex && !localization->has_mlb))
        return false;

    *audit = (StrongholdLocalizationAudit){0};
    if (localization->has_tex) {
        audit->tex_records = localization->tex.record_count;
        for (uint16_t section = 0u;
             section < STRONGHOLD_TEX_FILE_SECTION_COUNT;
             ++section) {
            const StrongholdTexSectionRange range =
                localization->tex.sections[section];
            bool section_has_text = false;
            bool section_has_cyrillic = false;
            for (uint32_t index = 0u; index < range.record_count; ++index) {
                StrongholdTexRecord record = {0};
                const uint8_t *text_utf16le = NULL;
                if (!stronghold_tex_get_record(
                        &localization->tex, section, index,
                        &record, &text_utf16le))
                    return false;
                if (record.code_units == 0u) {
                    ++audit->tex_empty_records;
                    continue;
                }
                ++audit->tex_nonempty_records;
                section_has_text = true;
                if (stronghold_tex_record_has_cyrillic(
                        &record, text_utf16le)) {
                    ++audit->tex_cyrillic_records;
                    section_has_cyrillic = true;
                } else {
                    ++audit->tex_non_cyrillic_records;
                }
            }
            if (section_has_text)
                ++audit->tex_sections_with_text;
            if (section_has_cyrillic)
                ++audit->tex_sections_with_cyrillic;
        }
    }

    if (localization->has_mlb) {
        audit->mlb_records = localization->mlb.record_count;
        for (uint32_t index = 0u;
             index < localization->mlb.record_count;
             ++index) {
            StrongholdMlbRecord record = {0};
            const uint8_t *text_le = NULL;
            if (!stronghold_mlb_get_record(
                    &localization->mlb, index, &record, &text_le))
                return false;
            if (record.utf16_code_units == 0u) {
                ++audit->mlb_empty_records;
                continue;
            }
            ++audit->mlb_nonempty_records;
            if (mlb_record_has_cyrillic(&record, text_le))
                ++audit->mlb_cyrillic_records;
            else
                ++audit->mlb_non_cyrillic_records;
        }
    }
    return true;
}
