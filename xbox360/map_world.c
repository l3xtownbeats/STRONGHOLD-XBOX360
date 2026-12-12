#include "map_world.h"
#include "map_directory.h"

enum { MAP_WORLD_LAYER_COUNT = 10u };
typedef struct { uint32_t id; uint8_t width; size_t bytes; } MapWorldLayerSpec;
static const MapWorldLayerSpec layers[MAP_WORLD_LAYER_COUNT] = {
    {1001u,2u,STRONGHOLD_MAP_WORLD_SECTION_1001_BYTES},
    {1002u,2u,STRONGHOLD_MAP_WORLD_SECTION_1002_BYTES},
    {1003u,4u,STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES},
    {1004u,2u,STRONGHOLD_MAP_WORLD_SECTION_1004_BYTES},
    {1005u,1u,STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES},
    {1006u,1u,STRONGHOLD_MAP_WORLD_SECTION_1006_BYTES},
    {1008u,2u,STRONGHOLD_MAP_WORLD_SECTION_1008_BYTES},
    {1036u,2u,STRONGHOLD_MAP_WORLD_SECTION_1036_BYTES},
    {1037u,1u,STRONGHOLD_MAP_WORLD_SECTION_1037_BYTES},
    {1045u,1u,STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES}
};
static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static const StrongholdMapSectionInfo *find_section(
    const StrongholdMapDirectory *directory, uint32_t id)
{
    if (directory == NULL) return NULL;
    for (uint32_t i=0u;i<directory->section_count;++i)
        if (directory->sections[i].id==id) return &directory->sections[i];
    return NULL;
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
    const StrongholdMapSectionInfo *entries[MAP_WORLD_LAYER_COUNT]={0};
    for(size_t i=0u;i<MAP_WORLD_LAYER_COUNT;++i){
        entries[i]=find_section(&container.directory,layers[i].id);
        if(entries[i]==NULL) return STRONGHOLD_MAP_WORLD_MISSING_SECTION;
        if(entries[i]->uncompressed_size!=layers[i].bytes)
            return STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH;
    }
    const StrongholdMapSectionInfo *availability_entry = find_section(&container.directory,1073u);
    if (availability_entry == NULL)
        return STRONGHOLD_MAP_WORLD_MISSING_SECTION;
    if (availability_entry->uncompressed_size != STRONGHOLD_MAP_WORLD_SECTION_1073_BYTES)
        return STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH;

    /* Fixed 200-byte payload stays off the persistent tile-layer arena. */
    uint8_t availability_payload[STRONGHOLD_MAP_WORLD_SECTION_1073_BYTES];
    size_t availability_decoded=0u;
    bool availability_crc=false;
    if (!stronghold_map_directory_decode_section(
            file,file_size,container.directory_offset,&container.directory,
            1073u,availability_payload,sizeof(availability_payload),
            &availability_decoded,&availability_crc) ||
        availability_decoded!=sizeof(availability_payload) || !availability_crc)
        return STRONGHOLD_MAP_WORLD_SECTION_DECODE_FAILED;

    size_t offset=0u;
    for(size_t i=0u;i<MAP_WORLD_LAYER_COUNT;++i){
        size_t decoded=0u; bool crc=false;
        if(!stronghold_map_directory_decode_section(
            file,file_size,container.directory_offset,&container.directory,
            layers[i].id,storage+offset,layers[i].bytes,&decoded,&crc) ||
            decoded!=layers[i].bytes || !crc)
            return STRONGHOLD_MAP_WORLD_SECTION_DECODE_FAILED;
        offset+=layers[i].bytes;
    }
    if(offset!=stronghold_map_world_required_storage())
        return STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH;
    StrongholdMapWorld candidate={0};
    for (uint32_t i=0u;i<STRONGHOLD_MAP_WORLD_BUILDING_AVAILABILITY_COUNT;++i) {
        const uint16_t value=read_le16(availability_payload+(size_t)i*2u);
        candidate.building_availability_values[i]=value;
        candidate.building_available[i]=(uint8_t)(value!=0u);
    }
    StrongholdMapTileLayer *views[MAP_WORLD_LAYER_COUNT]={
        &candidate.section_1001,&candidate.section_1002,&candidate.section_1003,
        &candidate.section_1004,&candidate.section_1005,&candidate.section_1006,
        &candidate.section_1008,&candidate.section_1036,&candidate.section_1037,
        &candidate.section_1045
    };
    offset=0u;
    for(size_t i=0u;i<MAP_WORLD_LAYER_COUNT;++i){
        if(!stronghold_map_tile_layer_init(
            storage+offset,layers[i].bytes,layers[i].width,views[i]))
            return STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH;
        offset+=layers[i].bytes;
    }
    candidate.loaded=true;
    candidate.map_version_tag=container.directory.metadata[0];
    candidate.section_count=container.directory.section_count;
    candidate.directory_offset=container.directory_offset;
    candidate.storage_bytes=offset;
    *world=candidate;
    return STRONGHOLD_MAP_WORLD_OK;
}
bool stronghold_map_world_get_building_availability(
    const StrongholdMapWorld *world,uint32_t entry_index,
    uint16_t *raw_value,bool *enabled)
{
    if(raw_value!=NULL) *raw_value=0u;
    if(enabled!=NULL) *enabled=false;
    if(world==NULL || raw_value==NULL || enabled==NULL || !world->loaded ||
       entry_index>=STRONGHOLD_MAP_WORLD_BUILDING_AVAILABILITY_COUNT) return false;
    *raw_value=world->building_availability_values[entry_index];
    *enabled=world->building_available[entry_index]!=0u;
    return true;
}
bool stronghold_map_world_get_tile_by_index(
    const StrongholdMapWorld *world,uint32_t index,StrongholdMapWorldTile *tile)
{
    uint32_t value=0u;
    if(tile!=NULL) *tile=(StrongholdMapWorldTile){0};
    if(world==NULL || tile==NULL || !world->loaded ||
       index>=STRONGHOLD_MAP_SERIALIZED_TILE_COUNT) return false;
    StrongholdMapWorldTile out={.serialized_index=index};
#define GET_LAYER(member,field,cast) \
    do { if(!stronghold_map_tile_layer_get(&world->member,index,&value)) return false; \
         out.field=(cast)value; } while(0)
    GET_LAYER(section_1001,section_1001,uint16_t);
    GET_LAYER(section_1002,section_1002,uint16_t);
    if(!stronghold_map_tile_layer_get(&world->section_1003,index,&out.section_1003))
        return false;
    GET_LAYER(section_1004,section_1004,uint16_t);
    GET_LAYER(section_1005,section_1005,uint8_t);
    GET_LAYER(section_1006,section_1006,uint8_t);
    GET_LAYER(section_1008,section_1008,uint16_t);
    GET_LAYER(section_1036,section_1036,uint16_t);
    GET_LAYER(section_1037,section_1037,uint8_t);
    GET_LAYER(section_1045,section_1045,uint8_t);
#undef GET_LAYER
    *tile=out;
    return true;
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
