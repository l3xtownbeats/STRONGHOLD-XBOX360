#include "map_world.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
enum { DIR_BYTES=2036u, VERSION_TAG=154u };
typedef struct { uint8_t *data; size_t size; size_t dir; } Fixture;
static void w32(uint8_t *p,uint32_t v)
{p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static void block(uint8_t *p,size_t *at,uint32_t n)
{w32(p+*at,n);*at+=4u;for(uint32_t i=0;i<n;++i)p[(*at)++]=0u;}
static Fixture make_fixture(bool has_1045,bool wrong_1003)
{
    const size_t n0=STRONGHOLD_MAP_WORLD_SECTION_1003_BYTES;
    const size_t n1=STRONGHOLD_MAP_WORLD_SECTION_1005_BYTES;
    const size_t n2=has_1045?STRONGHOLD_MAP_WORLD_SECTION_1045_BYTES:0u;
    const uint32_t count=has_1045?3u:2u;
    const size_t data_size=n0+n1+n2,dir=118u,total=dir+DIR_BYTES+data_size;
    uint8_t *p=(uint8_t *)calloc(total,1u);assert(p!=NULL);
    w32(p,UINT32_MAX);w32(p+4u,13u);w32(p+8u,513u);w32(p+12u,1u);w32(p+16u,0u);p[20]=0u;
    size_t at=21u;w32(p+at,21u);w32(p+at+4u,0u);w32(p+at+8u,0u);
    w32(p+at+12u,1u);w32(p+at+16u,1u);w32(p+at+20u,0u);p[at+24u]=0u;at+=25u;
    block(p,&at,8u);block(p,&at,28u);block(p,&at,12u);block(p,&at,4u);w32(p+at,0u);at+=4u;
    assert(at==dir);w32(p+at,DIR_BYTES);w32(p+at+4u,(uint32_t)data_size);w32(p+at+8u,count);
    const size_t a0=at+32u,a1=a0+400u,a2=a1+400u,a3=a2+400u,a4=a3+400u,trailing=a4+400u;
    w32(p+at+12u,VERSION_TAG);
    const uint32_t ids[3]={1003u,1005u,1045u};
    const size_t sizes[3]={n0,n1,n2};
    size_t offset=0u,data_at=at+DIR_BYTES;
    for(uint32_t i=0u;i<count;++i){
        uint32_t raw=(uint32_t)sizes[i],stored=raw;
        if(i==0u&&wrong_1003){raw=4u;stored=4u;}
        w32(p+a0+i*4u,raw);w32(p+a1+i*4u,stored);w32(p+a2+i*4u,ids[i]);
        w32(p+a3+i*4u,0u);w32(p+a4+i*4u,(uint32_t)offset);
        if(i==0u) for(uint32_t k=0;k<80400u;++k)
            w32(p+data_at+offset+(size_t)k*4u,UINT32_C(0xA5000000)|k);
        else if(i==1u) for(uint32_t k=0;k<80400u;++k)
            p[data_at+offset+k]=(uint8_t)k;
        else for(uint32_t k=0;k<80400u;++k)
            p[data_at+offset+k]=(uint8_t)(255u-(k&255u));
        offset+=stored;
    }
    w32(p+trailing,0u);return (Fixture){p,total,dir};
}
static void test_load_and_tile_lookup(void)
{
    Fixture f=make_fixture(true,false);
    uint8_t *storage=(uint8_t *)malloc(stronghold_map_world_required_storage());assert(storage!=NULL);
    StrongholdMapWorld w;
    assert(stronghold_map_world_load(f.data,f.size,storage,stronghold_map_world_required_storage(),&w)==STRONGHOLD_MAP_WORLD_OK);
    assert(w.loaded&&w.map_version_tag==VERSION_TAG&&w.section_count==3u&&w.directory_offset==f.dir);
    assert(w.section_1003.element_width==4u&&w.section_1005.element_width==1u&&w.section_1045.element_width==1u);
    const uint32_t index=39999u;StrongholdMapWorldTile tile;
    assert(stronghold_map_world_get_tile_by_index(&w,index,&tile));
    assert(tile.serialized_index==index&&tile.section_1003==(UINT32_C(0xA5000000)|index));
    assert(tile.section_1005==(index&255u)&&tile.section_1045==(255u-(index&255u)));
    StrongholdMapTilePosition pos;assert(stronghold_map_tile_position(index,&pos));
    assert(stronghold_map_world_get_tile(&w,pos.tile_x,pos.tile_y,&tile)&&tile.serialized_index==index);
    assert(!stronghold_map_world_get_tile(&w,0u,0u,&tile));
    assert(!stronghold_map_world_get_tile_by_index(&w,80400u,&tile));
    free(storage);free(f.data);
}
static void test_fail_closed(void)
{
    uint8_t *storage=(uint8_t *)malloc(stronghold_map_world_required_storage());assert(storage!=NULL);
    StrongholdMapWorld w;
    Fixture missing=make_fixture(false,false);
    assert(stronghold_map_world_load(missing.data,missing.size,storage,stronghold_map_world_required_storage(),&w)==STRONGHOLD_MAP_WORLD_MISSING_SECTION);
    assert(!w.loaded&&w.section_1003.data==NULL);free(missing.data);
    Fixture wrong=make_fixture(true,true);
    assert(stronghold_map_world_load(wrong.data,wrong.size,storage,stronghold_map_world_required_storage(),&w)==STRONGHOLD_MAP_WORLD_SECTION_SIZE_MISMATCH);
    assert(!w.loaded);free(wrong.data);
    Fixture valid=make_fixture(true,false);
    assert(stronghold_map_world_load(valid.data,valid.size,storage,stronghold_map_world_required_storage()-1u,&w)==STRONGHOLD_MAP_WORLD_STORAGE_TOO_SMALL);
    assert(!w.loaded);free(valid.data);free(storage);
}
int main(void){test_load_and_tile_lookup();test_fail_closed();puts("map_world: PASS (80,400 tiles; sections 1003/1005/1045)");return 0;}
