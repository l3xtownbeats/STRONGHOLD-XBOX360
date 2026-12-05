#ifndef STRONGHOLD_MAP_GM1_BINDING_H
#define STRONGHOLD_MAP_GM1_BINDING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "gm1_decode.h"
#include "map_gm1_draw_list.h"

typedef enum {
    STRONGHOLD_GM1_BINDING_NONE = 0,
    STRONGHOLD_GM1_BINDING_TILE_COLLECTION_PART,
    STRONGHOLD_GM1_BINDING_IMAGE
} StrongholdGm1BindingKind;

/* A validated description of one loaded MAP-1002 GM1 resource. For type 3,
 * collections must partition [0, entry_count) in entry order. Type 5 is a
 * direct image bank and must not provide tile collections. */
typedef struct {
    uint32_t data_type;
    uint32_t entry_count;
    uint32_t collection_count;
    const StrongholdGm1TileCollection *collections;
} StrongholdMapGm1ResourceBank;

typedef struct {
    StrongholdGm1BindingKind kind;
    uint32_t collection_index;
    uint32_t part_index;
    uint32_t image_index;
} StrongholdMapGm1Binding;

/*
 * Resolve each typed draw command to its actual decoded GM1 payload.
 * Type-3 records bind to a collection plus multipart index; type-5 records
 * bind directly to an image. No inferred collection or clamped index is used.
 * The call validates all commands before writing any binding output.
 */
bool stronghold_map_bind_gm1_draw_commands(
    const StrongholdMapGm1DrawCommand *commands,
    size_t command_count,
    const StrongholdMapGm1ResourceBank banks[STRONGHOLD_MAP_GM1_RESOURCE_COUNT],
    StrongholdMapGm1Binding *bindings,
    size_t binding_capacity);

#endif
