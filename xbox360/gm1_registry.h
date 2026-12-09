#ifndef STRONGHOLD_GM1_REGISTRY_H
#define STRONGHOLD_GM1_REGISTRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * One slot in the executable-defined GM1 registration order.
 * first_picture is a zero-based cumulative offset filled by the builder.
 * Zero-entry slots are retained because later slots must not be renumbered.
 */
typedef struct {
    const char *name;
    uint32_t entry_count;
    uint32_t first_picture;
} StrongholdGm1PictureFile;

typedef struct {
    const StrongholdGm1PictureFile *files;
    size_t file_count;
    uint32_t total_pictures;
} StrongholdGm1PictureRegistry;

/*
 * Build cumulative picture offsets in the exact order supplied by the
 * original executable's GM1 registration table. This function does not
 * guess or sort the order.
 */
bool stronghold_gm1_picture_registry_build(
    StrongholdGm1PictureFile *files,
    size_t file_count,
    StrongholdGm1PictureRegistry *registry);

/*
 * Resolve a MAP GFX-layer value (1-based global picture ID) to a GM1 slot
 * and zero-based entry index. Value zero means no picture and is rejected.
 */
bool stronghold_gm1_picture_registry_resolve(
    const StrongholdGm1PictureRegistry *registry,
    uint32_t map_picture_id,
    size_t *file_index,
    uint32_t *entry_index);

#endif
