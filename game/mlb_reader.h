#ifndef STRONGHOLD_MLB_READER_H
#define STRONGHOLD_MLB_READER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_MLB_HEADER_BYTES = 2u,
    STRONGHOLD_MLB_HEADER_MARKER = 1000u,
    STRONGHOLD_MLB_RECORD_HEADER_BYTES = 18u,
    STRONGHOLD_MLB_TRAILING_PADDING_BYTES = 16u,
    STRONGHOLD_MLB_MAX_FILE_BYTES = 256u * 1024u
};

typedef enum {
    STRONGHOLD_MLB_OK = 0,
    STRONGHOLD_MLB_INVALID_ARGUMENT,
    STRONGHOLD_MLB_FILE_TOO_SMALL,
    STRONGHOLD_MLB_FILE_TOO_LARGE,
    STRONGHOLD_MLB_BAD_HEADER,
    STRONGHOLD_MLB_BAD_PADDING,
    STRONGHOLD_MLB_INVALID_RECORD,
    STRONGHOLD_MLB_INVALID_UTF16
} StrongholdMlbStatus;

typedef struct {
    const uint8_t *image;
    size_t image_bytes;
    size_t records_end;
    uint32_t record_count;
} StrongholdMlbCatalog;

typedef struct {
    uint32_t record_index;
    uint32_t id_a;
    uint32_t id_b;
    uint32_t id_c;
    uint16_t flags;
    uint32_t text_units;
    const uint8_t *text_utf16le;
    size_t text_bytes;
} StrongholdMlbRecord;

/*
 * Opens the HD Stronghold MLB text database.
 *
 * The first WORD is the 1000 format marker, not the physical record count.
 * Records consist of three DWORD IDs, one WORD flags field, a DWORD UTF-16LE
 * code-unit count and exactly that many UTF-16LE code units. The file ends
 * with 16 zero padding bytes. All integers and UTF-16 units are little-endian.
 *
 * The caller owns image memory and must keep it alive for the catalog lifetime.
 */
StrongholdMlbStatus stronghold_mlb_catalog_open(
    const uint8_t *image,
    size_t image_bytes,
    StrongholdMlbCatalog *catalog);

/* Record indices are physical zero-based positions; duplicate ID triples are allowed. */
bool stronghold_mlb_catalog_get(
    const StrongholdMlbCatalog *catalog,
    uint32_t record_index,
    StrongholdMlbRecord *record);

/* Converts one record to NUL-terminated UTF-8; false means malformed or insufficient capacity. */
bool stronghold_mlb_record_to_utf8(
    const StrongholdMlbRecord *record,
    char *output,
    size_t output_capacity,
    size_t *output_bytes);

#endif
