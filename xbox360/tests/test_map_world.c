#include "map_world.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

enum { DIRECTORY_BYTES=2036u, VERSION_TAG=154u, LAYER_COUNT=10u };
typedef struct { uint32_t id,bytes; uint8_t width; } FixtureLayer;
static const FixtureLayer layers[LAYER_COUNT]={
    {1001u,STRONGHOLD_MAP_WORLD_SECTION_1001_BYTES,2u},
    {1002u,STRONGHOLD_MAP_WORLD_SECTION_1002_BYTES,2u},
    {1003u,STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES,4u},
    {1004u,STRONGHOLD_MAP_WORLD_SECTION_1004_BYTES,2u},
    {1005u,STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES,1u},
    {1006u,STRONGHOLD_MAP_WORLD_SECTION_1006_BYTES,1u},
    {1008u,STRONGHOLD_MAP_WORLD_SECTION_1008_BYTES,2u},
    {1036u,STRONGHOLD_MAP_WORLD_SECTION_1036_BYTES,2u},
    {1037u,STRONGHOLD_MAP_WORLD_SECTION_1037_BYTES,1u},
    {1045u,STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES,1u}
};
typedef struct { uint8_t *data; size_t size,dir; } Fixture;
static void put32(uint8_t *p,size_t o,uint32_t v)
{p[o]=(uint8_t)v;p[o+1]=(uint8_t)(v>>8);p[o+2]=(uint8_t)(v>>16);p[o+3]=(uint8_t)(v>>24);}
static void block(uint8_t *p,size_t *at,uint32_t n)
{put32(p,*at,n);*at+=4u;for(uint32_t i=0u;i<n;++i)p[(*at)++]=0u;}
static void fill_layer(uint8_t *dst,const FixtureLayer *l)
{
    for(uint32_t i=0u;i<STRONGHOLD_MAP_SERIALIZED_TILE_COUNT;++i){
        const uint32_t base=l->id*13u;
        if(l->id==1003u) put32(dst,(size_t)i*4u,UINT32_C(0xA5000000)|i);
        else if(l->width==2u){
            const uint16_t v=(uint16_t)(base+i);
            dst[(size_t)i*2u]=(uint8_t)v;dst[(size_t)i*2u+1u]=(uint8_t)(v>>8);
        }else dst[i]=(uint8_t)(base+i);
    }
}
static Fixture make_fixture(uint32_t omitted,uint32_t wrong)
{
    size_t data_size=0u;uint32_t count=0u;
    for(size_t i=0u;i<LAYER_COUNT;++i) if(layers[i].id!=omitted){
        data_size+=layers[i].id==wrong?4u:layers[i].bytes;++count;
    }
    const size_t dir=118u,total=dir+DIRECTORY_BYTES+data_size;
    uint8_t *f=(uint8_t *)calloc(total,1u);assert(f!=NULL);
    put32(f,0u,UINT32_MAX);put32(f,4u,13u);put32(f,8u,513u);
    put32(f,12u,1u);put32(f,16u,0u);f[20]=0u;
    size_t at=21u;put32(f,at,21u);put32(f,at+4u,0u);
    put32(f,at+8u,0u);put32(f,at+12u,1u);put32(f,at+16u,1u);
    put32(f,at+20u,0u);f[at+24u]=0u;at+=25u;
    block(f,&at,8u);block(f,&at,28u);block(f,&at,12u);block(f,&at,4u);
    put32(f,at,0u);at+=4u;assert(at==dir);
    put32(f,dir,DIRECTORY_BYTES);put32(f,dir+4u,(uint32_t)data_size);
    put32(f,dir+8u,count);put32(f,dir+12u,VERSION_TAG);
    const size_t au=dir+32u,as=au+400u,ai=as+400u,ac=ai+400u,ao=ac+400u;
    const size_t payload=dir+DIRECTORY_BYTES;
    size_t data_offset=0u;uint32_t entry=0u;
    for(size_t i=0u;i<LAYER_COUNT;++i){
        const FixtureLayer *l=&layers[i];if(l->id==omitted) continue;
        const uint32_t n=l->id==wrong?4u:l->bytes;
        put32(f,au+entry*4u,n);put32(f,as+entry*4u,n);
        put32(f,ai+entry*4u,l->id);put32(f,ac+entry*4u,0u);
        put32(f,ao+entry*4u,(uint32_t)data_offset);
        if(l->id==wrong) put32(f,payload+data_offset,0xDEADBEEFu);
        else fill_layer(f+payload+data_offset,l);
        data_offset+=n;++entry;
    }
    put32(f,ao+400u,0u);
    return (Fixture){f,total,dir};
}
static uint16_t expect16(uint32_t id,uint32_t i)
{return (uint16_t)(id*13u+i);}
static uint8_t expect8(uint32_t id,uint32_t i)
{return (uint8_t)(id*13u+i);}

static void test_all_ten_layers(void)
{
    Fixture f=make_fixture(0u,0u);
    size_t required=stronghold_map_world_required_storage();
    uint8_t *storage=(uint8_t *)malloc(required);assert(storage!=NULL);
    StrongholdMapWorld w;
    assert(stronghold_map_world_load(f.data,f.size,storage,required,&w)==STRONGHOLD_MAP_WORLD_OK);
    assert(w.loaded&&w.map_version_tag==VERSION_TAG&&w.section_count==LAYER_COUNT);
    assert(w.directory_offset==f.dir&&w.storage_bytes==required);
    assert(w.section_1001.element_width==2u&&w.section_1002.element_width==2u);
    assert(w.section_1003.element_width==4u&&w.section_1004.element_width==2u);
    assert(w.section_1005.element_width==1u&&w.section_1006.element_width==1u);
    assert(w.section_1008.element_width==2u&&w.section_1036.element_width==2u);
    assert(w.section_1037.element_width==1u&&w.section_1045.element_width==1u);
    const uint32_t i=39999u;StrongholdMapWorldTile tile;
    assert(stronghold_map_world_get_tile_by_index(&w,i,&tile));
    assert(tile.serialized_index==i);
    assert(tile.section_1001==expect16(1001u,i)&&tile.section_1002==expect16(1002u,i));
    assert(tile.section_1003==(UINT32_C(0xA5000000)|i));
    assert(tile.section_1004==expect16(1004u,i));
    assert(tile.section_1005==expect8(1005u,i)&&tile.section_1006==expect8(1006u,i));
    assert(tile.section_1008==expect16(1008u,i)&&tile.section_1036==expect16(1036u,i));
    assert(tile.section_1037==expect8(1037u,i)&&tile.section_1045==expect8(1045u,i));
    StrongholdMapTilePosition p;assert(stronghold_map_tile_position(i,&p));
    assert(stronghold_map_world_get_tile(&w,p.tile_x,p.tile_y,&tile));
    assert(tile.serialized_index==i);
    assert(!stronghold_map_world_get_tile(&w,0u,0u,&tile));
    assert(!stronghold_map_world_get_tile_by_index(&w,80400u,&tile));
    free(storage);free(f.data);
}
static void test_invalid_layers_fail_closed(void)
{
    const size_t required=stronghold_map_world_required_storage();
    uint8_t *storage=(uint8_t *)malloc(required);assert(storage!=NULL);
    StrongholdMapWorld w;
    Fixture missing=make_fixture(1045u,0u);
    assert(stronghold_map_world_load(missing.data,missing.size,storage,required,&w)==STRONGHOLD_MAP_WORLD_MISSING_SECTION);
    assert(!w.loaded&&w.section_1001.data==NULL);free(missing.data);
    Fixture wrong=make_fixture(0u,1003u);
    assert(stronghold_map_world_load(wrong.data,wrong.size,storage,required,&w)==STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH);
    assert(!w.loaded);free(wrong.data);
    Fixture valid=make_fixture(0u,0u);
    assert(stronghold_map_world_load(valid.data,valid.size,storage,required-1u,&w)==STRONGHOLD_MAP_WORLD_STORAGE_TOO_SMALL);
    assert(!w.loaded);free(valid.data);free(storage);
}
int main(void)
{
    test_all_ten_layers();test_invalid_layers_fail_closed();
    puts("map_world: PASS (80,400 tiles; ten source-verified MAP layers)");
    return 0;
}
