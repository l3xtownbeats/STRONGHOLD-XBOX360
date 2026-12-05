#ifndef STRONGHOLD_MAP_GM1_PLACEMENT_H
#define STRONGHOLD_MAP_GM1_PLACEMENT_H

#include <stdbool.h>
#include <stdint.h>

#include "gm1_decode.h"
#include "map_gm1_binding.h"

/* A verified local sprite rectangle anchored to a MAP tile lattice position.
 * This is not a world/screen transform: MAP elevation and gameplay semantics
 * remain unresolved. */
typedef struct {
    uint16_t tile_x;
    uint16_t tile_y;
    uint32_t local_x;
    uint32_t local_y;
    uint32_t width;
    uint32_t height;
    uint32_t serialized_index;
    StrongholdGm1BindingKind kind;
    uint32_t collection_index;
    uint32_t part_index;
    uint32_t image_index;
} StrongholdMapGm1PlacedPart;

/* Resolve one bound GM1 payload to its validated rectangle within its atlas.
 * Type-3 offsets are relative to the decoder's recorded collection origin;
 * type-5 offsets retain the image header origin. */
bool stronghold_map_gm1_place_bound_part(
    const StrongholdMapGm1DrawCommand *command,
    const StrongholdMapGm1Binding *binding,
    const StrongholdGm1TileCollection *collection,
    const StrongholdGm1EntryInfo *entry,
    StrongholdMapGm1PlacedPart *placed);

#endif
