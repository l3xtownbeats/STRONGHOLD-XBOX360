#ifndef STRONGHOLD_MAP_CATALOG_H
#define STRONGHOLD_MAP_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    STRONGHOLD_MAP_CATALOG_MAX_MAPS = 256,
    STRONGHOLD_MAP_CATALOG_PATH_BYTES = 512,
    STRONGHOLD_MAP_CATALOG_NAME_BYTES = 120
};

/* Xbox file paths and stored filenames use CP1251 for the NT ANSI adapter. */
typedef struct {
    char path[STRONGHOLD_MAP_CATALOG_PATH_BYTES];
    char filename[STRONGHOLD_MAP_CATALOG_NAME_BYTES];
} StrongholdMapCatalogEntry;

typedef struct {
    StrongholdMapCatalogEntry entries[STRONGHOLD_MAP_CATALOG_MAX_MAPS];
    uint32_t count;
    bool finalized;
} StrongholdMapCatalog;

void stronghold_map_catalog_init(StrongholdMapCatalog *catalog);
bool stronghold_map_catalog_add(StrongholdMapCatalog *catalog, const char *path);
bool stronghold_map_catalog_finalize(StrongholdMapCatalog *catalog);
uint32_t stronghold_map_catalog_count(const StrongholdMapCatalog *catalog);
const StrongholdMapCatalogEntry *stronghold_map_catalog_get(
    const StrongholdMapCatalog *catalog, uint32_t index);
uint32_t stronghold_map_catalog_find_filename(
    const StrongholdMapCatalog *catalog, const char *filename);

/* Convert a CP1251 catalogue filename to UTF-8 for the XSDK text atlas. */
bool stronghold_map_catalog_filename_utf8(
    const char *cp1251_name, char *output, size_t output_capacity);

#endif
