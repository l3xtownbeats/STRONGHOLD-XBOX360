#ifndef STRONGHOLD_TEX_READER_H
#define STRONGHOLD_TEX_READER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tex_sections.h"

enum {
    STRONGHOLD_TEX_OFFSET_COUNT = 250,
    STRONGHOLD_TEX_HEADER_BYTES = 1000
};

typedef enum {
    STRONGHOLD_TEX_OK = 0,
    STRONGHOLD_TEX_INVALID_ARGUMENT,
    STRONGHOLD_TEX_TRUNCATED_HEADER,
    STRONGHOLD_TEX_INVALID_OFFSETS,
    STRONGHOLD_TEX_TRUNCATED_STRING,
    STRONGHOLD_TEX_INVALID_UTF16,
    STRONGHOLD_TEX_RECORD_LIMIT_EXCEEDED,
    STRONGHOLD_TEX_OUT_OF_MEMORY
} StrongholdTexStatus;

typedef struct {
    uint32_t first_record;
    uint32_t record_count;
} StrongholdTexSectionRange;

typedef enum {
    STRONGHOLD_TEX_ENCODING_UTF16LE = 0,
    STRONGHOLD_TEX_ENCODING_CP1251_WIDENED = 1
} StrongholdTexEncoding;

typedef struct {
    uint32_t byte_offset;
    uint32_t code_units;
    StrongholdTexEncoding encoding;
} StrongholdTexRecord;

typedef struct {
    const uint8_t *bytes;
    size_t byte_count;
    StrongholdTexRecord *records;
    uint32_t record_count;
    StrongholdTexEncoding encoding;
    StrongholdTexSectionRange sections[STRONGHOLD_TEX_FILE_SECTION_COUNT];
    StrongholdTexStatus failure_status;
    uint16_t failure_section;
    uint32_t failure_byte_offset;
} StrongholdTexFile;

/*
 * Opens a little-endian Stronghold sh.tex table. Text offsets are relative
 * to byte 0x3E8 and measured in 16-bit code units. Native UTF-16LE strings and
 * legacy CP1251 bytes widened to 16-bit units are supported. Encoding is
 * detected file-wide and copied into each record. Each string is NUL
 * terminated; legacy variants may omit the second zero WORD only at a
 * terminal record exactly on a section boundary. All reads are bounds-checked.
 *
 * The input byte buffer remains owned by the caller and must outlive file.
 * stronghold_tex_close() frees only the parsed record index.
 */
StrongholdTexStatus stronghold_tex_open(
    const uint8_t *bytes, size_t byte_count, StrongholdTexFile *file);
const char *stronghold_tex_status_name(StrongholdTexStatus status);
void stronghold_tex_close(StrongholdTexFile *file);

bool stronghold_tex_get_record(
    const StrongholdTexFile *file,
    uint16_t section,
    uint32_t index,
    StrongholdTexRecord *record,
    const uint8_t **text_utf16le);

bool stronghold_tex_record_has_cyrillic(
    const StrongholdTexRecord *record,
    const uint8_t *text_utf16le);

bool stronghold_tex_record_to_utf8(
    const StrongholdTexRecord *record,
    const uint8_t *text_utf16le,
    char *output,
    size_t output_capacity,
    size_t *written_bytes);

#endif
