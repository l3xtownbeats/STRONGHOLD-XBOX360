#include "mlb_reader.h"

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

static bool valid_utf16le(const uint8_t *bytes, size_t byte_count)
{
    if ((byte_count & 1u) != 0u)
        return false;

    size_t offset = 0u;
    while (offset < byte_count) {
        const uint16_t first = read_u16_le(bytes + offset);
        if (first == 0u)
            return false;
        offset += 2u;

        if (first >= 0xD800u && first <= 0xDBFFu) {
            if (byte_count - offset < 2u)
                return false;
            const uint16_t second = read_u16_le(bytes + offset);
            if (second < 0xDC00u || second > 0xDFFFu)
                return false;
            offset += 2u;
        } else if (first >= 0xDC00u && first <= 0xDFFFu) {
            return false;
        }
    }
    return true;
}

static StrongholdMlbStatus read_record_at(
    const StrongholdMlbCatalog *catalog,
    size_t offset,
    uint32_t record_index,
    StrongholdMlbRecord *record,
    size_t *next_offset)
{
    if (catalog == NULL || catalog->image == NULL || record == NULL ||
        next_offset == NULL || offset > catalog->records_end ||
        catalog->records_end - offset < STRONGHOLD_MLB_RECORD_HEADER_BYTES)
        return STRONGHOLD_MLB_INVALID_RECORD;

    const uint8_t *header = catalog->image + offset;
    const uint32_t text_units = read_u32_le(header + 14u);
    const size_t text_offset = offset + STRONGHOLD_MLB_RECORD_HEADER_BYTES;
    const size_t remaining = catalog->records_end - text_offset;
    if ((uint64_t)text_units > (uint64_t)(remaining / 2u))
        return STRONGHOLD_MLB_INVALID_RECORD;

    const size_t text_bytes = (size_t)text_units * 2u;
    const uint8_t *text = catalog->image + text_offset;
    if (!valid_utf16le(text, text_bytes))
        return STRONGHOLD_MLB_INVALID_UTF16;

    *record = (StrongholdMlbRecord){
        .record_index = record_index,
        .id_a = read_u32_le(header),
        .id_b = read_u32_le(header + 4u),
        .id_c = read_u32_le(header + 8u),
        .flags = read_u16_le(header + 12u),
        .text_units = text_units,
        .text_utf16le = text,
        .text_bytes = text_bytes
    };
    *next_offset = text_offset + text_bytes;
    return STRONGHOLD_MLB_OK;
}

StrongholdMlbStatus stronghold_mlb_catalog_open(
    const uint8_t *image,
    size_t image_bytes,
    StrongholdMlbCatalog *catalog)
{
    if (image == NULL || catalog == NULL)
        return STRONGHOLD_MLB_INVALID_ARGUMENT;
    *catalog = (StrongholdMlbCatalog){0};

    if (image_bytes < STRONGHOLD_MLB_HEADER_BYTES +
                      STRONGHOLD_MLB_RECORD_HEADER_BYTES +
                      STRONGHOLD_MLB_TRAILING_PADDING_BYTES)
        return STRONGHOLD_MLB_FILE_TOO_SMALL;
    if (image_bytes > STRONGHOLD_MLB_MAX_FILE_BYTES)
        return STRONGHOLD_MLB_FILE_TOO_LARGE;
    if (read_u16_le(image) != STRONGHOLD_MLB_HEADER_MARKER)
        return STRONGHOLD_MLB_BAD_HEADER;

    const size_t records_end =
        image_bytes - STRONGHOLD_MLB_TRAILING_PADDING_BYTES;
    for (size_t i = records_end; i < image_bytes; ++i) {
        if (image[i] != 0u)
            return STRONGHOLD_MLB_BAD_PADDING;
    }

    StrongholdMlbCatalog candidate = {
        .image = image,
        .image_bytes = image_bytes,
        .records_end = records_end,
        .record_count = 0u
    };

    size_t cursor = STRONGHOLD_MLB_HEADER_BYTES;
    while (cursor < records_end) {
        StrongholdMlbRecord record = {0};
        size_t next_offset = 0u;
        const StrongholdMlbStatus record_status = read_record_at(
            &candidate, cursor, candidate.record_count, &record, &next_offset);
        if (record_status != STRONGHOLD_MLB_OK)
            return record_status;
        if (next_offset <= cursor)
            return STRONGHOLD_MLB_INVALID_RECORD;
        if (candidate.record_count == UINT32_MAX)
            return STRONGHOLD_MLB_INVALID_RECORD;
        ++candidate.record_count;
        cursor = next_offset;
    }

    if (cursor != records_end || candidate.record_count == 0u)
        return STRONGHOLD_MLB_INVALID_RECORD;

    *catalog = candidate;
    return STRONGHOLD_MLB_OK;
}

bool stronghold_mlb_catalog_get(
    const StrongholdMlbCatalog *catalog,
    uint32_t record_index,
    StrongholdMlbRecord *record)
{
    if (catalog == NULL || catalog->image == NULL || record == NULL ||
        record_index >= catalog->record_count)
        return false;

    size_t cursor = STRONGHOLD_MLB_HEADER_BYTES;
    for (uint32_t index = 0u; index <= record_index; ++index) {
        size_t next_offset = 0u;
        StrongholdMlbRecord current = {0};
        if (read_record_at(catalog, cursor, index, &current, &next_offset) !=
            STRONGHOLD_MLB_OK)
            return false;
        if (index == record_index) {
            *record = current;
            return true;
        }
        cursor = next_offset;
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
    size_t byte_count = 0u;
    if (codepoint <= 0x7Fu) {
        bytes[0] = (uint8_t)codepoint;
        byte_count = 1u;
    } else if (codepoint <= 0x7FFu) {
        bytes[0] = (uint8_t)(0xC0u | (codepoint >> 6));
        bytes[1] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        byte_count = 2u;
    } else if (codepoint <= 0xFFFFu) {
        bytes[0] = (uint8_t)(0xE0u | (codepoint >> 12));
        bytes[1] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[2] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        byte_count = 3u;
    } else if (codepoint <= 0x10FFFFu) {
        bytes[0] = (uint8_t)(0xF0u | (codepoint >> 18));
        bytes[1] = (uint8_t)(0x80u | ((codepoint >> 12) & 0x3Fu));
        bytes[2] = (uint8_t)(0x80u | ((codepoint >> 6) & 0x3Fu));
        bytes[3] = (uint8_t)(0x80u | (codepoint & 0x3Fu));
        byte_count = 4u;
    } else {
        return false;
    }

    if (*used >= capacity || byte_count >= capacity - *used)
        return false;
    memcpy(output + *used, bytes, byte_count);
    *used += byte_count;
    output[*used] = '\0';
    return true;
}

bool stronghold_mlb_record_to_utf8(
    const StrongholdMlbRecord *record,
    char *output,
    size_t output_capacity,
    size_t *output_bytes)
{
    if (output_bytes != NULL)
        *output_bytes = 0u;
    if (record == NULL || output == NULL || output_capacity == 0u ||
        record->text_utf16le == NULL ||
        (uint64_t)record->text_units * 2u > (uint64_t)SIZE_MAX ||
        record->text_bytes != (size_t)record->text_units * 2u ||
        !valid_utf16le(record->text_utf16le, record->text_bytes))
        return false;

    output[0] = '\0';
    size_t used = 0u;
    size_t offset = 0u;
    while (offset < record->text_bytes) {
        const uint16_t first = read_u16_le(record->text_utf16le + offset);
        offset += 2u;
        uint32_t codepoint = first;

        if (first >= 0xD800u && first <= 0xDBFFu) {
            const uint16_t second = read_u16_le(record->text_utf16le + offset);
            offset += 2u;
            codepoint = 0x10000u +
                (((uint32_t)first - 0xD800u) << 10) +
                ((uint32_t)second - 0xDC00u);
        }

        if (!append_utf8(output, output_capacity, &used, codepoint)) {
            output[0] = '\0';
            return false;
        }
    }

    if (output_bytes != NULL)
        *output_bytes = used;
    return true;
}
