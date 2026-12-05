#include "map_gm1_placement.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    StrongholdMapGm1DrawCommand command = { 0 };
    command.tile_x = 17u;
    command.tile_y = 29u;
    command.serialized_index = 1234u;
    command.local_record = 1230u;

    StrongholdGm1TileCollection collection = { 0 };
    collection.width = 120u;
    collection.height = 80u;
    collection.origin_x = 40u;
    collection.origin_y = 12u;
    collection.part_count = 2u;
    collection.first_entry = 1229u;

    StrongholdGm1EntryInfo entry = { 0 };
    entry.data_type = 3u;
    entry.width = 30u;
    entry.height = 20u;
    entry.offset_x = 50u;
    entry.offset_y = 22u;
    entry.horizontal_offset = 3u;
    entry.part = 1u;
    entry.parts = 2u;

    StrongholdMapGm1Binding binding = { 0 };
    binding.kind = STRONGHOLD_GM1_BINDING_TILE_COLLECTION_PART;
    binding.collection_index = 7u;
    binding.part_index = 1u;

    StrongholdMapGm1PlacedPart placed;
    memset(&placed, 0xA5, sizeof(placed));
    assert(stronghold_map_gm1_place_bound_part(
        &command, &binding, &collection, &entry, &placed));
    assert(placed.tile_x == 17u && placed.tile_y == 29u);
    assert(placed.local_x == 13u && placed.local_y == 10u);
    assert(placed.width == 30u && placed.height == 20u);
    assert(placed.serialized_index == 1234u);
    assert(placed.collection_index == 7u && placed.part_index == 1u);

    StrongholdMapGm1PlacedPart before = placed;
    entry.offset_x = 20u; /* Would place the part before the collection origin. */
    assert(!stronghold_map_gm1_place_bound_part(
        &command, &binding, &collection, &entry, &placed));
    assert(memcmp(&placed, &before, sizeof(placed)) == 0);

    entry.offset_x = 50u;
    entry.horizontal_offset = 3u;
    entry.offset_y = 22u;
    entry.width = 200u; /* Rectangle exceeds collection bounds. */
    assert(!stronghold_map_gm1_place_bound_part(
        &command, &binding, &collection, &entry, &placed));

    binding.kind = STRONGHOLD_GM1_BINDING_IMAGE;
    binding.image_index = command.local_record;
    entry.data_type = 5u;
    entry.width = 12u;
    entry.height = 9u;
    entry.offset_x = 4u;
    entry.offset_y = 6u;
    assert(stronghold_map_gm1_place_bound_part(
        &command, &binding, NULL, &entry, &placed));
    assert(placed.local_x == 4u && placed.local_y == 6u);
    assert(placed.width == 12u && placed.height == 9u);

    binding.kind = STRONGHOLD_GM1_BINDING_NONE;
    assert(!stronghold_map_gm1_place_bound_part(
        &command, &binding, NULL, &entry, &placed));

    puts("PASS: verified GM1 multipart/direct-image local placement");
    return 0;
}
