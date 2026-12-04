#ifndef STRONGHOLD_LOCALE_CATALOG_H
#define STRONGHOLD_LOCALE_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_SHLC_HEADER_BYTES = 32u,
    STRONGHOLD_SHLC_ENTRY_BYTES = 12u,
    STRONGHOLD_SHLC_MAX_FILE_BYTES = 8u * 1024u * 1024u
};

typedef enum {
    STRONGHOLD_SHLC_OK = 0,
    STRONGHOLD_SHLC_INVALID_ARGUMENT,
    STRONGHOLD_SHLC_FILE_TOO_SMALL,
    STRONGHOLD_SHLC_FILE_TOO_LARGE,
    STRONGHOLD_SHLC_BAD_MAGIC,
    STRONGHOLD_SHLC_UNSUPPORTED_VERSION,
    STRONGHOLD_SHLC_INVALID_HEADER,
    STRONGHOLD_SHLC_INVALID_DIRECTORY,
    STRONGHOLD_SHLC_INVALID_PAYLOAD,
    STRONGHOLD_SHLC_INVALID_UTF8,
    STRONGHOLD_SHLC_CRC_MISMATCH
} StrongholdShlcStatus;

typedef struct {
    const uint8_t *image;
    size_t image_bytes;
    uint32_t entry_count;
    uint32_t directory_offset;
    uint32_t payload_offset;
    uint32_t payload_bytes;
} StrongholdLocaleCatalog;

/* Opens a complete SHLC v1 image produced by tools/localization/compile_locale.py.
 * All SHLC integer fields are big-endian; payload strings are validated UTF-8.
 * The caller owns image memory and must keep it alive for the catalog lifetime.
 */
StrongholdShlcStatus stronghold_locale_catalog_open(
    const uint8_t *image,
    size_t image_bytes,
    StrongholdLocaleCatalog *catalog);

/* Returns a NUL-terminated UTF-8 value borrowed from image; no allocation occurs. */
bool stronghold_locale_catalog_get(
    const StrongholdLocaleCatalog *catalog,
    uint32_t key,
    const char **text,
    size_t *text_bytes);

/* CRC-32/ISO-HDLC over the directory and payload region, matching zlib.crc32. */
uint32_t stronghold_locale_crc32(const uint8_t *data, size_t byte_count);

#endif
