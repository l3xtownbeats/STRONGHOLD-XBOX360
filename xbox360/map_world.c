#include "map_world.h"
#include <string.h>
#include "map_directory.h"
enum { MAP_S1003=1003u, MAP_S1005=1005u, MAP_S1045=1045u };

static const StrongholdMapSectionInfo *find_section(
    const StrongholdMapDirectory *directory,uint32_t id)
{
    if(directory==NULL) return NULL;
    for(uint32_t i=0u;i<directory->section_count;++i)
        if(directory->sections[i].id==id) return &directory->sections[i];
    return NULL;
}
static bool decode_layer(
    const uint8_t *file,size_t file_size,size_t dir_offset,
    const StrongholdMapDirectory *directory,uint32_t id,
    uint8_t *out,size_t expected)
{
    size_t decoded=0u; bool crc=false;
    if(!stronghold_map_directory_decode_section(file,file_size,dir_offset,
        directory,id,out,expected,&decoded,&crc)) return false;
    return decoded==expected && crc;
}
size_t stronghold_map_world_required_storage(void)
{
    return (size_t)STRONGHOLD_MAP_WORLD_STORAGE_BYTES;
}
StrongholdMapWorldStatus stronghold_map_world_load(
    const uint8_t *file,size_t file_size,uint8_t *storage,size_t capacity,
    StrongholdMapWorld *world)
{
    if(world!=NULL) *world=(StrongholdMapWorld){0};
    if(file==NULL || storage==NULL || world==NULL)
        return STRONGHOLD_MAP_WORLD_INVALID_ARGUMENT;
    if(capacity<stronghold_map_world_required_storage())
        return STRONGHOLD_MAP_WORLD_STORAGE_TOO_SMALL;
    StrongholdMapContainer container={0};
    if(!stronghold_map_container_parse(file,file_size,&container))
        return STRONGHOLD_MAP_WORLD_INVALID_CONTAINER;
    const StrongholdMapSectionInfo *s1003=find_section(&container.directory,MAP_S1003);
    const StrongholdMapSectionInfo *s1005=find_section(&container.directory,MAP_S1005);
    const StrongholdMapSectionInfo *s1045=find_section(&container.directory,MAP_S1045);
    if(s1003==NULL || s1005==NULL || s1045==NULL)
        return STRONGHOLD_MAP_WORLD_MISSING_SECTION;
    if(s1003->uncompressed_size!=STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES ||
       s1005->uncompressed_size!=STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES ||
       s1045->uncompressed_size!=STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES)
        return STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH;
    const size_t o1003=0u;
    const size_t o1005=o1003+STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES;
    const size_t o1045=o1005+STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES;
    if(!decode_layer(file,file_size,container.directory_offset,&container.directory,
            MAP_S1003,storage+o1003,STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES) ||
       !decode_layer(file,file_size,container.directory_offset,&container.directory,
            MAP_S1005,storage+o1005,STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES) ||
       !decode_layer(file,file_size,container.directory_offset,&container.directory,
            MAP_S1045,storage+o1045,STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES))
        return STRONGHOLD_MAP_WORLD_SECTION_DECODE_FAILED;
    StrongholdMapWorld result={0};
    if(!stronghold_map_tile_layer_init(storage+o1003,STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES,
            4u,&result.section_1003) ||
       !stronghold_map_tile_layer_init(storage+o1005,STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES,
            1u,&result.section_1005) ||
       !stronghold_map_tile_layer_init(storage+o1045,STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES,
            1u,&result.section_1045))
        return STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH;
    result.loaded=true;
    result.map_version_tag=container.directory.metadata[0];
    result.section_count=container.directory.section_count;
    result.directory_offset=container.directory_offset;
    result.storage_bytes=stronghold_map_world_required_storage();
    *world=result;
    return STRONGHOLD_MAP_WORLD_OK;
}
bool stronghold_map_world_get_tile_by_index(
    const StrongholdMapWorld *world,uint32_t index,StrongholdMapWorldTile *tile)
{
    if(tile!=NULL) *tile=(StrongholdMapWorldTile){0};
    if(world==NULL || tile==NULL || !world->loaded ||
       index>=STRONGHOLD_MAP_SERIALIZED_TILE_COUNT) return false;
    StrongholdMapWorldTile result={0}; result.serialized_index=index;
    if(!stronghold_map_tile_layer_get(&world->section_1003,index,&result.section_1003) ||
       !stronghold_map_tile_layer_get(&world->section_1005,index,&result.section_1005) ||
       !stronghold_map_tile_layer_get(&world->section_1045,index,&result.section_1045))
        return false;
    *tile=result; return true;
}
bool stronghold_map_world_get_tile(
    const StrongholdMapWorld *world,uint32_t x,uint32_t y,StrongholdMapWorldTile *tile)
{
    if(tile!=NULL) *tile=(StrongholdMapWorldTile){0};
    if(tile==NULL) return false;
    uint32_t index=0u;
    if(!stronghold_map_tile_index_from_position(x,y,&index)) return false;
    return stronghold_map_world_get_tile_by_index(world,index,tile);
}
