#include "tex_reader.h"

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


static uint32_t cp1251_to_unicode(uint8_t value)
{
    static const uint16_t high_table[128] = {
        0x0402u, 0x0403u, 0x201Au, 0x0453u, 0x201Eu, 0x2026u, 0x2020u, 0x2021u,
        0x20ACu, 0x2030u, 0x0409u, 0x2039u, 0x040Au, 0x040Cu, 0x040Bu, 0x040Fu,
        0x0452u, 0x2018u, 0x2019u, 0x201Cu, 0x201Du, 0x2022u, 0x2013u, 0x2014u,
        0xFFFDu, 0x2122u, 0x0459u, 0x203Au, 0x045Au, 0x045Cu, 0x045Bu, 0x045Fu,
        0x00A0u, 0x040Eu, 0x045Eu, 0x0408u, 0x00A4u, 0x0490u, 0x00A6u, 0x00A7u,
        0x0401u, 0x00A9u, 0x0404u, 0x00ABu, 0x00ACu, 0x00ADu, 0x00AEu, 0x0407u,
        0x00B0u, 0x00B1u, 0x0406u, 0x0456u, 0x0491u, 0x00B5u, 0x00B6u, 0x00B7u,
        0x0451u, 0x2116u, 0x0454u, 0x00BBu, 0x0458u, 0x0405u, 0x0455u, 0x0457u,
        0x0410u, 0x0411u, 0x0412u, 0x0413u, 0x0414u, 0x0415u, 0x0416u, 0x0417u,
        0x0418u, 0x0419u, 0x041Au, 0x041Bu, 0x041Cu, 0x041Du, 0x041Eu, 0x041Fu,
        0x0420u, 0x0421u, 0x0422u, 0x0423u, 0x0424u, 0x0425u, 0x0426u, 0x0427u,
        0x0428u, 0x0429u, 0x042Au, 0x042Bu, 0x042Cu, 0x042Du, 0x042Eu, 0x042Fu,
        0x0430u, 0x0431u, 0x0432u, 0x0433u, 0x0434u, 0x0435u, 0x0436u, 0x0437u,
        0x0438u, 0x0439u, 0x043Au, 0x043Bu, 0x043Cu, 0x043Du, 0x043Eu, 0x043Fu,
        0x0440u, 0x0441u, 0x0442u, 0x0443u, 0x0444u, 0x0445u, 0x0446u, 0x0447u,
        0x0448u, 0x0449u, 0x044Au, 0x044Bu, 0x044Cu, 0x044Du, 0x044Eu, 0x044Fu
    };
    return value < 0x80u ? value : high_table[(size_t)value - 0x80u];
}

static uint32_t decode_unit(uint16_t value, StrongholdTexEncoding encoding)
{
    if (encoding == STRONGHOLD_TEX_ENCODING_CP1251_WIDENED && value <= 0x00FFu)
        return cp1251_to_unicode((uint8_t)value);
    return value;
}

static bool is_cyrillic(uint32_t codepoint)
{
    return (codepoint >= 0x0400u && codepoint <= 0x052Fu) ||
           (codepoint >= 0xA640u && codepoint <= 0xA69Fu);
}

static bool utf16le_valid(const uint8_t *text, uint32_t code_units)
{
    for (uint32_t i = 0u; i < code_units; ++i) {
        const uint16_t first = read_u16_le(text + (size_t)i * 2u);
        if (first >= 0xD800u && first <= 0xDBFFu) {
            if (i + 1u >= code_units)
                return false;
            const uint16_t second = read_u16_le(text + (size_t)(i + 1u) * 2u);
            if (second < 0xDC00u || second > 0xDFFFu)
                return false;
            ++i;
        } else if (first >= 0xDC00u && first <= 0xDFFFu) {
            return false;
        }
    }
    return true;
}

static StrongholdTexStatus scan_section(
    const uint8_t *bytes,
    size_t byte_count,
    size_t start,
    size_t raw_end,
    uint32_t *record_count,
    StrongholdTexRecord *records,
    uint32_t record_capacity)
{
    if (bytes == NULL || record_count == NULL)
        return STRONGHOLD_TEX_INVALID_ARGUMENT;
    *record_count = 0u;
    if (start > raw_end || raw_end > byte_count)
        return STRONGHOLD_TEX_INVALID_OFFSETS;

    const size_t section_end = raw_end >= 9u ? raw_end - 9u : 0u;
    size_t cursor = start;
    while (cursor < section_end) {
        size_t terminator = cursor;
        bool found_terminator = false;
        while (terminator <= raw_end && raw_end - terminator >= 2u) {
            if (bytes[terminator] == 0u && bytes[terminator + 1u] == 0u) {
                found_terminator = true;
                break;
            }
            if (raw_end - terminator < 4u)
                break;
            terminator += 2u;
        }
        if (!found_terminator)
            return STRONGHOLD_TEX_TRUNCATED_STRING;

        const size_t text_bytes = terminator - cursor;
        if ((text_bytes & 1u) != 0u ||
            text_bytes > (size_t)UINT32_MAX * 2u)
            return STRONGHOLD_TEX_TRUNCATED_STRING;
        const uint32_t code_units = (uint32_t)(text_bytes / 2u);
        if (!utf16le_valid(bytes + cursor, code_units))
            return STRONGHOLD_TEX_INVALID_UTF16;

        const size_t trailing = raw_end - terminator;
        size_t next = 0u;
        if (trailing == 2u)
            next = raw_end; /* Legacy HD sections may end with a single NUL. */
        else if (trailing >= 4u)
            next = terminator + 4u;
        else
            return STRONGHOLD_TEX_TRUNCATED_STRING;
        if (next <= cursor || next > raw_end)
            return STRONGHOLD_TEX_TRUNCATED_STRING;
        if (*record_count == UINT32_MAX)
            return STRONGHOLD_TEX_RECORD_LIMIT_EXCEEDED;
        if (records != NULL) {
            if (*record_count >= record_capacity)
                return STRONGHOLD_TEX_RECORD_LIMIT_EXCEEDED;
            records[*record_count].byte_offset = (uint32_t)cursor;
            records[*record_count].code_units = code_units;
        }
        ++*record_count;
        cursor = next;
    }
    return STRONGHOLD_TEX_OK;
}


static void classify_encoding(StrongholdTexFile *file)
{
    uint32_t native_records = 0u;
    uint32_t cp1251_records = 0u;
    uint32_t cp1251_units = 0u;
    for (uint32_t i = 0u; i < file->record_count; ++i) {
        const StrongholdTexRecord *record = &file->records[i];
        const uint8_t *text = file->bytes + record->byte_offset;
        bool native_hit = false;
        bool cp1251_hit = false;
        for (uint32_t j = 0u; j < record->code_units; ++j) {
            const uint16_t unit = read_u16_le(text + (size_t)j * 2u);
            if (is_cyrillic((uint32_t)unit))
                native_hit = true;
            if (is_cyrillic(decode_unit(
                    unit, STRONGHOLD_TEX_ENCODING_CP1251_WIDENED))) {
                cp1251_hit = true;
                ++cp1251_units;
            }
            if (unit >= 0xD800u && unit <= 0xDBFFu)
                ++j;
        }
        if (native_hit)
            ++native_records;
        if (cp1251_hit)
            ++cp1251_records;
    }

    /* Match the audited HD detection rule; native Unicode Russian wins otherwise. */
    if (cp1251_records >= 8u && cp1251_units >= 32u &&
        cp1251_records > native_records * 4u) {
        file->encoding = STRONGHOLD_TEX_ENCODING_CP1251_WIDENED;
        file->cyrillic_record_count = cp1251_records;
    } else {
        file->encoding = STRONGHOLD_TEX_ENCODING_UTF16LE;
        file->cyrillic_record_count = native_records;
    }
}

StrongholdTexStatus stronghold_tex_open(
    const uint8_t *bytes, size_t byte_count, StrongholdTexFile *file)
{
    if (bytes == NULL || file == NULL)
        return STRONGHOLD_TEX_INVALID_ARGUMENT;
    *file = (StrongholdTexFile){0};
    if (byte_count < STRONGHOLD_TEX_HEADER_BYTES)
        return STRONGHOLD_TEX_TRUNCATED_HEADER;

    uint32_t offsets[STRONGHOLD_TEX_OFFSET_COUNT];
    const size_t max_units = (byte_count - STRONGHOLD_TEX_HEADER_BYTES) / 2u;
    for (uint32_t i = 0u; i < STRONGHOLD_TEX_OFFSET_COUNT; ++i) {
        offsets[i] = read_u32_le(bytes + (size_t)i * 4u);
        if ((size_t)offsets[i] > max_units ||
            (i != 0u && offsets[i] < offsets[i - 1u]))
            return STRONGHOLD_TEX_INVALID_OFFSETS;
    }

    uint32_t total_records = 0u;
    for (uint16_t section = 0u;
         section < STRONGHOLD_TEX_FILE_SECTION_COUNT;
         ++section) {
        const size_t start = STRONGHOLD_TEX_HEADER_BYTES +
                             (size_t)offsets[section] * 2u;
        const size_t raw_end = STRONGHOLD_TEX_HEADER_BYTES +
                               (size_t)offsets[section + 1u] * 2u;
        uint32_t count = 0u;
        const StrongholdTexStatus status = scan_section(
            bytes, byte_count, start, raw_end, &count, NULL, 0u);
        if (status != STRONGHOLD_TEX_OK)
            return status;
        if (count > UINT32_MAX - total_records)
            return STRONGHOLD_TEX_RECORD_LIMIT_EXCEEDED;
        total_records += count;
    }

    if (total_records != 0u) {
        const size_t allocation_bytes =
            (size_t)total_records * sizeof(StrongholdTexRecord);
        if (allocation_bytes / sizeof(StrongholdTexRecord) !=
            (size_t)total_records)
            return STRONGHOLD_TEX_RECORD_LIMIT_EXCEEDED;
        file->records = (StrongholdTexRecord *)calloc(1u, allocation_bytes);
        if (file->records == NULL)
            return STRONGHOLD_TEX_OUT_OF_MEMORY;
    }

    uint32_t record_cursor = 0u;
    for (uint16_t section = 0u;
         section < STRONGHOLD_TEX_FILE_SECTION_COUNT;
         ++section) {
        const size_t start = STRONGHOLD_TEX_HEADER_BYTES +
                             (size_t)offsets[section] * 2u;
        const size_t raw_end = STRONGHOLD_TEX_HEADER_BYTES +
                               (size_t)offsets[section + 1u] * 2u;
        uint32_t count = 0u;
        const StrongholdTexStatus status = scan_section(
            bytes, byte_count, start, raw_end, &count,
            file->records == NULL ? NULL : file->records + record_cursor,
            total_records - record_cursor);
        if (status != STRONGHOLD_TEX_OK) {
            free(file->records);
            *file = (StrongholdTexFile){0};
            return status;
        }
        file->sections[section].first_record = record_cursor;
        file->sections[section].record_count = count;
        record_cursor += count;
    }

    file->bytes = bytes;
    file->byte_count = byte_count;
    file->record_count = total_records;
    classify_encoding(file);
    return STRONGHOLD_TEX_OK;
}

void stronghold_tex_close(StrongholdTexFile *file)
{
    if (file == NULL)
        return;
    free(file->records);
    *file = (StrongholdTexFile){0};
}

bool stronghold_tex_get_record(
    const StrongholdTexFile *file,
    uint16_t section,
    uint32_t index,
    StrongholdTexRecord *record,
    const uint8_t **text_utf16le)
{
    if (file == NULL || file->bytes == NULL || record == NULL ||
        text_utf16le == NULL || section >= STRONGHOLD_TEX_FILE_SECTION_COUNT)
        return false;
    const StrongholdTexSectionRange range = file->sections[section];
    if (index >= range.record_count ||
        range.first_record > file->record_count ||
        index > file->record_count - range.first_record - 1u)
        return false;
    *record = file->records[range.first_record + index];
    *text_utf16le = file->bytes + record->byte_offset;
    return true;
}

bool stronghold_tex_record_has_cyrillic(
    const StrongholdTexFile *file,
    const StrongholdTexRecord *record,
    const uint8_t *text_utf16le)
{
    if (file == NULL || record == NULL || text_utf16le == NULL)
        return false;
    for (uint32_t i = 0u; i < record->code_units; ++i) {
        const uint16_t unit = read_u16_le(text_utf16le + (size_t)i * 2u);
        if (is_cyrillic(decode_unit(unit, file->encoding)))
            return true;
        if (unit >= 0xD800u && unit <= 0xDBFFu)
            ++i;
    }
    return false;
}
static bool append_utf8(
    char *output,
    size_t capacity,
    size_t *used,
    uint32_t codepoint)
{
    uint8_t bytes[4];
    size_t count;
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
    } else {
        bytes[0] = (uint8_t)(0xF0u | (codepoint >> 18));
        bytes[1] = (uint8_t)(0x80u | ((codepoint >> 12) & 0x3Fu));
        bytes[2] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[3] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        count = 4u;
    }
    if (*used >= capacity || count > capacity - *used - 1u)
        return false;
    memcpy(output + *used, bytes, count);
    *used += count;
    output[*used] = '\0';
    return true;
}

bool stronghold_tex_record_to_utf8(
    const StrongholdTexFile *file,
    const StrongholdTexRecord *record,
    const uint8_t *text_utf16le,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (output != NULL && output_capacity != 0u)
        output[0] = '\0';
    if (file == NULL || record == NULL || text_utf16le == NULL ||
        output == NULL || output_capacity == 0u ||
        !utf16le_valid(text_utf16le, record->code_units))
        return false;

    size_t used = 0u;
    for (uint32_t i = 0u; i < record->code_units; ++i) {
        const uint16_t first = read_u16_le(text_utf16le + (size_t)i * 2u);
        uint32_t codepoint = decode_unit(first, file->encoding);
        if (first >= 0xD800u && first <= 0xDBFFu) {
            const uint16_t second =
                read_u16_le(text_utf16le + (size_t)(i + 1u) * 2u);
            codepoint = 0x10000u +
                (((uint32_t)first - 0xD800u) << 10) +
                ((uint32_t)second - 0xDC00u);
            ++i;
        }
        if (!append_utf8(output, output_capacity, &used, codepoint)) {
            output[0] = '\0';
            return false;
        }
    }
    if (written_bytes != NULL)
        *written_bytes = used;
    return true;
}
