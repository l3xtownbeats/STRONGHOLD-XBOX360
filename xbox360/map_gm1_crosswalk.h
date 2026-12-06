#ifndef STRONGHOLD_MAP_GM1_CROSSWALK_H
#define STRONGHOLD_MAP_GM1_CROSSWALK_H

#include <stdbool.h>
#include <stdint.h>

/* Resource identities recovered from the retail executable's ordered GM1
 * registry and audited against MAP section 1002. These six ranges are
 * identical in Stronghold 2001 and Stronghold HD. This is a record crosswalk,
 * not a claim that section 1002 alone defines all terrain rendering semantics. */
typedef enum {
    STRONGHOLD_MAP_GM1_LAND8 = 0,
    STRONGHOLD_MAP_GM1_CHEVRONS,
    STRONGHOLD_MAP_GM1_SEA8,
    STRONGHOLD_MAP_GM1_CLIFFS,
    STRONGHOLD_MAP_GM1_LAND3,
    STRONGHOLD_MAP_GM1_GOODS,
    STRONGHOLD_MAP_GM1_RESOURCE_COUNT
} StrongholdMapGm1Resource;

typedef struct {
    StrongholdMapGm1Resource resource;
    uint16_t local_record;
} StrongholdMapGm1Record;

typedef struct {
    StrongholdMapGm1Resource resource;
    const char *name;
    const char *filename;
    uint16_t global_first;
    uint16_t global_last;
    uint16_t record_count;
    uint8_t gm1_type;
} StrongholdMapGm1ResourceInfo;

/* Exact resource identity and record domain from the executable-derived
 * GM1 registry. Type 3 is TYPE_TILE; type 5 is ARGB1555 and uses the image
 * decoder rather than the TYPE_TILE diamond/TGX decoder. */
bool stronghold_map_gm1_get_resource_info(
    StrongholdMapGm1Resource resource,
    StrongholdMapGm1ResourceInfo *info);

/* Returns false for global IDs not in the six MAP-1002-referenced ranges. */
bool stronghold_map_gm1_resolve_record(
    uint16_t global_record, StrongholdMapGm1Record *resolved);

const char *stronghold_map_gm1_resource_name(
    StrongholdMapGm1Resource resource);

#endif
