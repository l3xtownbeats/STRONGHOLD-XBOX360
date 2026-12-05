#ifndef STRONGHOLD_MAP_GM1_CATALOG_H
#define STRONGHOLD_MAP_GM1_CATALOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "gm1_decode.h"
#include "map_gm1_crosswalk.h"
#include "map_gm1_draw_list.h"
#include "map_gm1_binding.h"

enum { STRONGHOLD_MAP_GM1_MAX_RECORDS = 2048 };

typedef struct {
    uint16_t record_count;
    uint8_t gm1_type;
    StrongholdGm1EntryInfo *entries;
    uint16_t *collection_first;
    uint8_t *collection_part;
    uint8_t *collection_parts;
    StrongholdGm1TileCollection *collections;
    uint16_t collection_count;
    bool loaded;
} StrongholdMapGm1CatalogResource;

typedef struct {
    StrongholdMapGm1CatalogResource resources[STRONGHOLD_MAP_GM1_RESOURCE_COUNT];
    uint32_t loaded_count;
} StrongholdMapGm1Catalog;

typedef struct {
    StrongholdMapGm1Resource resource;
    uint16_t global_record;
    uint16_t local_record;
    uint16_t collection_first_entry;
    uint8_t collection_part;
    uint8_t collection_part_count;
    StrongholdGm1EntryInfo entry;
} StrongholdMapGm1ResolvedRecord;

typedef struct {
    uint32_t resolved_references;
    uint32_t type3_references;
    uint32_t type5_references;
    uint32_t multipart_part_references;
    uint32_t resource_reference_counts[STRONGHOLD_MAP_GM1_RESOURCE_COUNT];
    uint32_t unique_local_records[STRONGHOLD_MAP_GM1_RESOURCE_COUNT];
    uint32_t referenced_collections[STRONGHOLD_MAP_GM1_RESOURCE_COUNT];
} StrongholdMapGm1CatalogStats;

/* Copy validated record metadata from one executable-registered GM1 resource.
 * The source bytes may be released after this call; the catalog owns only its
 * compact metadata arrays, not the original game asset payload. */
bool stronghold_map_gm1_catalog_add_resource(
    StrongholdMapGm1Catalog *catalog,
    StrongholdMapGm1Resource resource,
    const uint8_t *file_data,
    size_t file_size);

/* True only after all six MAP-1002 resources have been loaded and validated. */
bool stronghold_map_gm1_catalog_is_complete(
    const StrongholdMapGm1Catalog *catalog);

/* Borrow lightweight resource-bank views for the typed binding adapter.
 * Returned collection pointers remain owned by catalog and are valid until free. */
bool stronghold_map_gm1_catalog_get_resource_banks(
    const StrongholdMapGm1Catalog *catalog,
    StrongholdMapGm1ResourceBank banks[STRONGHOLD_MAP_GM1_RESOURCE_COUNT]);

/* Resolve a global MAP-1002 record into a real GM1 header and multipart group. */
bool stronghold_map_gm1_catalog_resolve(
    const StrongholdMapGm1Catalog *catalog,
    uint16_t global_record,
    StrongholdMapGm1ResolvedRecord *resolved);

/* Validate a typed MAP draw-list against the complete six-file catalog. */
bool stronghold_map_gm1_catalog_analyze_draw_list(
    const StrongholdMapGm1Catalog *catalog,
    const StrongholdMapGm1DrawCommand *commands,
    size_t command_count,
    StrongholdMapGm1CatalogStats *stats);

void stronghold_map_gm1_catalog_free(StrongholdMapGm1Catalog *catalog);

#endif
