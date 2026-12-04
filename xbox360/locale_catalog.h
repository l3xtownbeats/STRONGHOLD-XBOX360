#ifndef STRONGHOLD_LOCALE_CATALOG_H
#define STRONGHOLD_LOCALE_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_LOCALE_HEADER_BYTES = 32,
    STRONGHOLD_LOCALE_DIRECTORY_ENTRY_BYTES = 12,
    STRONGHOLD_LOCALE_VERSION = 1,
    STRONGHOLD_LOCALE_MAX_FILE_BYTES = 8 * 1024 * 1024,
    STRONGHOLD_LOCALE_KEY_TEX = 1
};

typedef struct {
    const uint8_t *bytes;
    size_t file_size;
    uint32_t entry_count;
    uint32_t directory_offset;
    uint32_t payload_offset;
    uint32_t payload_bytes;
} StrongholdLocaleCatalog;

/*
 * SHLC v1 uses a big-endian header and sorted key directory, followed by
 * NUL-terminated UTF-8 strings. Caller owns file_data and keeps it alive
 * until stronghold_locale_catalog_close().
 */
bool stronghold_locale_catalog_open(
    StrongholdLocaleCatalog *catalog,
    const uint8_t *file_data,
    size_t file_size);
void stronghold_locale_catalog_close(StrongholdLocaleCatalog *catalog);
const char *stronghold_locale_catalog_get(
    const StrongholdLocaleCatalog *catalog,
    uint32_t key);
uint32_t stronghold_locale_catalog_count(const StrongholdLocaleCatalog *catalog);

static inline uint32_t stronghold_locale_tex_key(uint16_t section, uint16_t index)
{
    return ((uint32_t)STRONGHOLD_LOCALE_KEY_TEX << 24) |
           ((uint32_t)section << 16) |
           (uint32_t)index;
}

#endif
