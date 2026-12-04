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

static uint32_t cp1251_to_unicode(uint8_t value)
{
    static const uint16_t high[128] = {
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
    return value < 0x80u ? (uint32_t)value : (uint32_t)high[value - 0x80u];
}

static bool is_cyrillic_codepoint(uint32_t codepoint)
{
    return (codepoint >= 0x0400u && codepoint <= 0x052Fu) ||
           (codepoint >= 0xA640u && codepoint <= 0xA69Fu);
}

static StrongholdTexEncoding detect_encoding(
    const uint8_t *bytes,
    const StrongholdTexRecord *records,
    uint32_t record_count)
{
    uint32_t native_cyrillic_records = 0u;
    uint32_t widened_cyrillic_records = 0u;
    uint32_t widened_cyrillic_units = 0u;

    for (uint32_t record_index = 0u; record_index < record_count; ++record_index) {
        const StrongholdTexRecord *record = &records[record_index];
        bool native_in_record = false;
        bool widened_in_record = false;
        for (uint32_t unit_index = 0u; unit_index < record->code_units; ++unit_index) {
            const uint16_t raw = read_u16_le(
                bytes + record->byte_offset + (size_t)unit_index * 2u);
            if (is_cyrillic_codepoint((uint32_t)raw)) {
                native_in_record = true;
            } else if (raw <= 0xFFu &&
                       is_cyrillic_codepoint(cp1251_to_unicode((uint8_t)raw))) {
                widened_in_record = true;
                if (widened_cyrillic_units != UINT32_MAX)
                    ++widened_cyrillic_units;
            }
        }
        if (native_in_record && native_cyrillic_records != UINT32_MAX)
            ++native_cyrillic_records;
        if (widened_in_record && widened_cyrillic_records != UINT32_MAX)
            ++widened_cyrillic_records;
    }

    /*
     * Require strong file-wide CP1251 evidence. This prevents isolated
     * accented characters in a Unicode table from changing its encoding.
     * Characters above 0xFF are preserved as Unicode when converting.
     */
    if (widened_cyrillic_records >= 8u &&
        widened_cyrillic_units >= 32u &&
        widened_cyrillic_records > native_cyrillic_records * 4u)
        return STRONGHOLD_TEX_ENCODING_CP1251_WIDENED;
    return STRONGHOLD_TEX_ENCODING_UTF16LE;
}

static uint32_t record_codepoint(
    const StrongholdTexRecord *record, uint16_t raw)
{
    if (record->encoding == STRONGHOLD_TEX_ENCODING_CP1251_WIDENED &&
        raw <= 0xFFu)
        return cp1251_to_unicode((uint8_t)raw);
    return (uint32_t)raw;
}

static StrongholdTexStatus scan_section(
    const uint8_t *bytes,
    size_t byte_count,
    size_t start,
    size_t raw_end,
    uint32_t *record_count,
    StrongholdTexRecord *records,
    uint32_t record_capacity,
    size_t *failure_offset)
{
    if (failure_offset != NULL)
        *failure_offset = start;
    if (bytes == NULL || record_count == NULL)
        return STRONGHOLD_TEX_INVALID_ARGUMENT;
    *record_count = 0u;
    if (start > raw_end || raw_end > byte_count) {
        if (failure_offset != NULL)
            *failure_offset = start;
        return STRONGHOLD_TEX_INVALID_OFFSETS;
    }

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
        if (!found_terminator) {
            if (failure_offset != NULL)
                *failure_offset = cursor;
            return STRONGHOLD_TEX_TRUNCATED_STRING;
        }

        const size_t text_bytes = terminator - cursor;
        if ((text_bytes & 1u) != 0u ||
            text_bytes > (size_t)UINT32_MAX * 2u) {
            if (failure_offset != NULL)
                *failure_offset = cursor;
            return STRONGHOLD_TEX_TRUNCATED_STRING;
        }
        const uint32_t code_units = (uint32_t)(text_bytes / 2u);
        if (!utf16le_valid(bytes + cursor, code_units)) {
            if (failure_offset != NULL)
                *failure_offset = cursor;
            return STRONGHOLD_TEX_INVALID_UTF16;
        }

        /*
         * Most records have a two-WORD terminator (the UTF-16 NUL plus a
         * second zero WORD). A verified original sh.tex variant ends the
         * final record in selected sections with only the UTF-16 NUL WORD:
         * it occupies the exact last two bytes of that section. Accept that
         * form only at the section boundary; never relax interior records.
         */
        size_t next = 0u;
        const size_t bytes_after_terminator = raw_end - terminator;
        if (bytes_after_terminator == 2u) {
            next = raw_end;
        } else if (bytes_after_terminator >= 4u) {
            next = terminator + 4u;
        } else {
            if (failure_offset != NULL)
                *failure_offset = terminator;
            return STRONGHOLD_TEX_TRUNCATED_STRING;
        }
        if (next <= cursor) {
            if (failure_offset != NULL)
                *failure_offset = cursor;
            return STRONGHOLD_TEX_TRUNCATED_STRING;
        }
        if (*record_count == UINT32_MAX) {
            if (failure_offset != NULL)
                *failure_offset = cursor;
            return STRONGHOLD_TEX_RECORD_LIMIT_EXCEEDED;
        }
        if (records != NULL) {
            if (*record_count >= record_capacity) {
                if (failure_offset != NULL)
                    *failure_offset = cursor;
                return STRONGHOLD_TEX_RECORD_LIMIT_EXCEEDED;
            }
            records[*record_count].byte_offset = (uint32_t)cursor;
            records[*record_count].code_units = code_units;
        }
        ++*record_count;
        cursor = next;
    }
    return STRONGHOLD_TEX_OK;
}

StrongholdTexStatus stronghold_tex_open(
    const uint8_t *bytes, size_t byte_count, StrongholdTexFile *file)
{
    if (bytes == NULL || file == NULL)
        return STRONGHOLD_TEX_INVALID_ARGUMENT;
    *file = (StrongholdTexFile){0};
    file->failure_status = STRONGHOLD_TEX_INVALID_ARGUMENT;
    file->failure_section = UINT16_MAX;
    if (byte_count < STRONGHOLD_TEX_HEADER_BYTES) {
        file->failure_status = STRONGHOLD_TEX_TRUNCATED_HEADER;
        file->failure_byte_offset = (uint32_t)byte_count;
        return STRONGHOLD_TEX_TRUNCATED_HEADER;
    }

    uint32_t offsets[STRONGHOLD_TEX_OFFSET_COUNT];
    const size_t max_units = (byte_count - STRONGHOLD_TEX_HEADER_BYTES) / 2u;
    for (uint32_t i = 0u; i < STRONGHOLD_TEX_OFFSET_COUNT; ++i) {
        offsets[i] = read_u32_le(bytes + (size_t)i * 4u);
        if ((size_t)offsets[i] > max_units ||
            (i != 0u && offsets[i] < offsets[i - 1u])) {
            file->failure_status = STRONGHOLD_TEX_INVALID_OFFSETS;
            /* Point to the first offset in the invalid adjacent pair. */
            file->failure_byte_offset = (i - 1u) * 4u;
            return STRONGHOLD_TEX_INVALID_OFFSETS;
        }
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
        size_t failure_offset = start;
        const StrongholdTexStatus status = scan_section(
            bytes, byte_count, start, raw_end, &count, NULL, 0u,
            &failure_offset);
        if (status != STRONGHOLD_TEX_OK) {
            file->failure_status = status;
            file->failure_section = section;
            file->failure_byte_offset = failure_offset > UINT32_MAX
                ? UINT32_MAX : (uint32_t)failure_offset;
            return status;
        }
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
        if (file->records == NULL) {
            file->failure_status = STRONGHOLD_TEX_OUT_OF_MEMORY;
            return STRONGHOLD_TEX_OUT_OF_MEMORY;
        }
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
        size_t failure_offset = start;
        const StrongholdTexStatus status = scan_section(
            bytes, byte_count, start, raw_end, &count,
            file->records == NULL ? NULL : file->records + record_cursor,
            total_records - record_cursor, &failure_offset);
        if (status != STRONGHOLD_TEX_OK) {
            file->failure_status = status;
            file->failure_section = section;
            file->failure_byte_offset = failure_offset > UINT32_MAX
                ? UINT32_MAX : (uint32_t)failure_offset;
            free(file->records);
            file->records = NULL;
            file->record_count = 0u;
            return status;
        }
        file->sections[section].first_record = record_cursor;
        file->sections[section].record_count = count;
        record_cursor += count;
    }

    file->bytes = bytes;
    file->byte_count = byte_count;
    file->record_count = total_records;
    file->encoding = detect_encoding(bytes, file->records, file->record_count);
    file->failure_status = STRONGHOLD_TEX_OK;
    file->failure_section = UINT16_MAX;
    file->failure_byte_offset = 0u;
    for (uint32_t index = 0u; index < file->record_count; ++index)
        file->records[index].encoding = file->encoding;
    return STRONGHOLD_TEX_OK;
}

const char *stronghold_tex_status_name(StrongholdTexStatus status)
{
    static const char *const names[] = {
        "OK",
        "INVALID_ARGUMENT",
        "TRUNCATED_HEADER",
        "INVALID_OFFSETS",
        "TRUNCATED_STRING",
        "INVALID_UTF16",
        "RECORD_LIMIT_EXCEEDED",
        "OUT_OF_MEMORY"
    };
    const size_t count = sizeof(names) / sizeof(names[0]);
    return (unsigned)status < count ? names[(unsigned)status] : "UNKNOWN";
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
    const StrongholdTexRecord *record,
    const uint8_t *text_utf16le)
{
    if (record == NULL || text_utf16le == NULL)
        return false;
    for (uint32_t i = 0u; i < record->code_units; ++i) {
        const uint16_t raw = read_u16_le(text_utf16le + (size_t)i * 2u);
        if (is_cyrillic_codepoint(record_codepoint(record, raw)))
            return true;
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
    const StrongholdTexRecord *record,
    const uint8_t *text_utf16le,
    char *output,
    size_t output_capacity,
    size_t *written_bytes)
{
    if (written_bytes != NULL)
        *written_bytes = 0u;
    if (record == NULL || text_utf16le == NULL || output == NULL ||
        output_capacity == 0u ||
        !utf16le_valid(text_utf16le, record->code_units))
        return false;

    size_t used = 0u;
    output[0] = '\0';
    for (uint32_t i = 0u; i < record->code_units; ++i) {
        const uint16_t first = read_u16_le(text_utf16le + (size_t)i * 2u);
        uint32_t codepoint = record_codepoint(record, first);
        if (first >= 0xD800u && first <= 0xDBFFu) {
            const uint16_t second =
                read_u16_le(text_utf16le + (size_t)(i + 1u) * 2u);
            codepoint = 0x10000u +
                (((uint32_t)first - 0xD800u) << 10) +
                ((uint32_t)second - 0xDC00u);
            ++i;
        }
        if (!append_utf8(output, output_capacity, &used, codepoint))
            return false;
    }
    if (written_bytes != NULL)
        *written_bytes = used;
    return true;
}
