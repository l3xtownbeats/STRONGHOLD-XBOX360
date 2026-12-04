#include "mlb_reader.h"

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

static bool bytes_are_zero(const uint8_t *bytes, size_t byte_count)
{
    for (size_t i = 0u; i < byte_count; ++i) {
        if (bytes[i] != 0u)
            return false;
    }
    return true;
}

static bool valid_utf16le(const uint8_t *text, uint32_t code_units)
{
    for (uint32_t i = 0u; i < code_units; ++i) {
        const uint16_t unit = read_u16_le(text + (size_t)i * 2u);
        if (unit >= 0xD800u && unit <= 0xDBFFu) {
            if (i + 1u >= code_units)
                return false;
            const uint16_t low = read_u16_le(text + (size_t)(i + 1u) * 2u);
            if (low < 0xDC00u || low > 0xDFFFu)
                return false;
            ++i;
        } else if (unit >= 0xDC00u && unit <= 0xDFFFu) {
            return false;
        }
    }
    return true;
}

static StrongholdMlbStatus decode_record(
    const uint8_t *bytes,
    size_t byte_count,
    size_t offset,
    StrongholdMlbRecord *record,
    const uint8_t **text_le,
    size_t *next_offset)
{
    if (bytes == NULL || record == NULL || text_le == NULL || next_offset == NULL)
        return STRONGHOLD_MLB_INVALID_ARGUMENT;
    if (offset > byte_count || byte_count - offset < STRONGHOLD_MLB_RECORD_HEADER_BYTES)
        return STRONGHOLD_MLB_TRUNCATED_RECORD_HEADER;

    const uint8_t *header = bytes + offset;
    const uint32_t text_units = read_u32_le(header + 14u);
    const size_t remaining_after_header =
        byte_count - offset - STRONGHOLD_MLB_RECORD_HEADER_BYTES;
    if ((uint64_t)text_units > (uint64_t)remaining_after_header / 2u)
        return STRONGHOLD_MLB_TRUNCATED_TEXT;

    const size_t text_bytes = (size_t)text_units * 2u;
    const uint8_t *text = header + STRONGHOLD_MLB_RECORD_HEADER_BYTES;
    if (!valid_utf16le(text, text_units))
        return STRONGHOLD_MLB_INVALID_UTF16;

    record->field_0 = read_u32_le(header);
    record->field_1 = read_u32_le(header + 4u);
    record->field_2 = read_u32_le(header + 8u);
    record->flags = read_u16_le(header + 12u);
    record->utf16_code_units = text_units;
    record->text_offset = offset + STRONGHOLD_MLB_RECORD_HEADER_BYTES;
    *text_le = text;
    *next_offset = offset + STRONGHOLD_MLB_RECORD_HEADER_BYTES + text_bytes;
    return STRONGHOLD_MLB_OK;
}

StrongholdMlbStatus stronghold_mlb_open(
    const uint8_t *bytes, size_t byte_count, StrongholdMlbFile *file)
{
    if (bytes == NULL || file == NULL)
        return STRONGHOLD_MLB_INVALID_ARGUMENT;
    *file = (StrongholdMlbFile){0};
    if (byte_count < sizeof(uint16_t))
        return STRONGHOLD_MLB_TRUNCATED_FILE_HEADER;

    const uint16_t header_word = read_u16_le(bytes);
    if (header_word == 0u)
        return STRONGHOLD_MLB_INVALID_FILE_HEADER;

    size_t offset = sizeof(uint16_t);
    uint32_t record_count = 0u;
    while (offset < byte_count) {
        const size_t remaining = byte_count - offset;
        if (remaining < STRONGHOLD_MLB_RECORD_HEADER_BYTES) {
            if (remaining > 17u || !bytes_are_zero(bytes + offset, remaining))
                return STRONGHOLD_MLB_INVALID_PADDING;
            break;
        }

        StrongholdMlbRecord record = {0};
        const uint8_t *text_le = NULL;
        size_t next_offset = 0u;
        const StrongholdMlbStatus status = decode_record(
            bytes, byte_count, offset, &record, &text_le, &next_offset);
        (void)text_le;
        if (status != STRONGHOLD_MLB_OK)
            return status;
        if (record_count == UINT32_MAX || record_count >= header_word)
            return STRONGHOLD_MLB_RECORD_LIMIT_EXCEEDED;
        ++record_count;
        if (next_offset <= offset)
            return STRONGHOLD_MLB_TRUNCATED_TEXT;
        offset = next_offset;
    }

    if (record_count == 0u)
        return STRONGHOLD_MLB_NO_RECORDS;

    file->bytes = bytes;
    file->byte_count = byte_count;
    file->header_word = header_word;
    file->record_count = record_count;
    file->records_end_offset = offset;
    file->padding_bytes = (uint8_t)(byte_count - offset);
    return STRONGHOLD_MLB_OK;
}

bool stronghold_mlb_get_record(
    const StrongholdMlbFile *file,
    uint32_t record_index,
    StrongholdMlbRecord *record,
    const uint8_t **text_le)
{
    if (file == NULL || file->bytes == NULL || record == NULL || text_le == NULL ||
        record_index >= file->record_count)
        return false;

    size_t offset = sizeof(uint16_t);
    for (uint32_t index = 0u; index <= record_index; ++index) {
        size_t next_offset = 0u;
        const StrongholdMlbStatus status = decode_record(
            file->bytes, file->byte_count, offset, record, text_le, &next_offset);
        if (status != STRONGHOLD_MLB_OK)
            return false;
        if (index == record_index)
            return true;
        offset = next_offset;
    }
    return false;
}
