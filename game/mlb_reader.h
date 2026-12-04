#ifndef STRONGHOLD_MLB_READER_H
#define STRONGHOLD_MLB_READER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { STRONGHOLD_MLB_RECORD_HEADER_BYTES = 18u };

typedef enum {
    STRONGHOLD_MLB_OK = 0,
    STRONGHOLD_MLB_INVALID_ARGUMENT,
    STRONGHOLD_MLB_TRUNCATED_FILE_HEADER,
    STRONGHOLD_MLB_INVALID_FILE_HEADER,
    STRONGHOLD_MLB_NO_RECORDS,
    STRONGHOLD_MLB_RECORD_LIMIT_EXCEEDED,
    STRONGHOLD_MLB_TRUNCATED_RECORD_HEADER,
    STRONGHOLD_MLB_TRUNCATED_TEXT,
    STRONGHOLD_MLB_INVALID_UTF16,
    STRONGHOLD_MLB_INVALID_PADDING
} StrongholdMlbStatus;

typedef struct {
    uint32_t field_0;
    uint32_t field_1;
    uint32_t field_2;
    uint16_t flags;
    uint32_t utf16_code_units;
    size_t text_offset;
} StrongholdMlbRecord;

typedef struct {
    const uint8_t *bytes;
    size_t byte_count;
    uint16_t header_word;
    uint32_t record_count;
    size_t records_end_offset;
    uint8_t padding_bytes;
} StrongholdMlbFile;

/*
 * Opens a little-endian MLB string table without assuming host byte order.
 * The first 16-bit value is retained as header metadata and an upper bound;
 * the physical record count is determined from validated record boundaries.
 * Up to 17 zero padding bytes are accepted after the last complete record.
 *
 * Text remains in UTF-16LE byte form. Do not cast text_le to uint16_t on Xenon.
 */
StrongholdMlbStatus stronghold_mlb_open(
    const uint8_t *bytes, size_t byte_count, StrongholdMlbFile *file);

/* Returns a record and a pointer to its UTF-16LE text bytes. */
bool stronghold_mlb_get_record(
    const StrongholdMlbFile *file,
    uint32_t record_index,
    StrongholdMlbRecord *record,
    const uint8_t **text_le);

#endif
