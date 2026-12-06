#include "map_gm1_scene_store.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void prepare_part(StrongholdMapGm1PlacedPart *p,
                         uint32_t index, uint32_t local_x)
{
    StrongholdMapTilePosition position;
    assert(stronghold_map_tile_position(index, &position));
    *p = (StrongholdMapGm1PlacedPart){
        .tile_x=position.tile_x,.tile_y=position.tile_y,
        .serialized_index=index,.local_x=local_x,.local_y=3u,
        .width=30u,.height=16u,
        .kind=STRONGHOLD_GM1_BINDING_IMAGE,.image_index=local_x+100u
    };
}

static void test_transactional_persistence(void)
{
    StrongholdMapGm1SceneStore store={0};
    const StrongholdMapGm1ScenePart *parts=(const StrongholdMapGm1ScenePart *)1;
    size_t count=99u; uint64_t revision=99u;
    assert(!stronghold_map_gm1_scene_store_view(&store,&parts,&count,&revision));
    assert(parts==NULL&&count==0u&&revision==0u);

    StrongholdMapGm1PlacedPart placed[3];
    prepare_part(&placed[0],2u,10u);
    prepare_part(&placed[1],5u,20u);
    prepare_part(&placed[2],9u,30u);
    assert(stronghold_map_gm1_scene_store_replace(&store,placed,3u));
    assert(stronghold_map_gm1_scene_store_view(&store,&parts,&count,&revision));
    assert(parts!=NULL&&count==3u&&revision==1u);
    assert(parts[0].serialized_index==2u&&parts[0].image_index==110u);
    assert(parts[1].serialized_index==5u&&parts[1].image_index==120u);
    assert(parts[2].serialized_index==9u&&parts[2].image_index==130u);
    const StrongholdMapGm1ScenePart *const previous=parts;
    const StrongholdMapGm1ScenePart snapshot[3]={parts[0],parts[1],parts[2]};

    StrongholdMapGm1PlacedPart invalid[3];
    memcpy(invalid,placed,sizeof(invalid));
    invalid[1].serialized_index=invalid[0].serialized_index;
    assert(!stronghold_map_gm1_scene_store_replace(&store,invalid,3u));
    assert(stronghold_map_gm1_scene_store_view(&store,&parts,&count,&revision));
    assert(parts==previous&&count==3u&&revision==1u);
    assert(memcmp(parts,snapshot,sizeof(snapshot))==0);

    memcpy(invalid,placed,sizeof(invalid));
    invalid[2].tile_x=(uint16_t)((invalid[2].tile_x+1u)%400u);
    assert(!stronghold_map_gm1_scene_store_replace(&store,invalid,3u));
    assert(stronghold_map_gm1_scene_store_view(&store,&parts,&count,&revision));
    assert(parts==previous&&revision==1u);

    StrongholdMapGm1PlacedPart second;
    prepare_part(&second,804u,77u);
    assert(stronghold_map_gm1_scene_store_replace(&store,&second,1u));
    assert(stronghold_map_gm1_scene_store_view(&store,&parts,&count,&revision));
    assert(count==1u&&revision==2u);
    assert(parts[0].serialized_index==804u&&parts[0].image_index==177u);

    assert(stronghold_map_gm1_scene_store_replace(&store,NULL,0u));
    assert(stronghold_map_gm1_scene_store_view(&store,&parts,&count,&revision));
    assert(parts==NULL&&count==0u&&revision==3u);
    assert(!stronghold_map_gm1_scene_store_replace(
        &store,NULL,STRONGHOLD_MAP_GM1_SCENE_STORE_MAX_PARTS+1u));

    stronghold_map_gm1_scene_store_clear(&store);
    assert(!stronghold_map_gm1_scene_store_view(&store,&parts,&count,&revision));
    assert(parts==NULL&&count==0u);
    stronghold_map_gm1_scene_store_clear(&store);
}

int main(void)
{
    test_transactional_persistence();
    puts("map_gm1_scene_store: PASS (transactional scene ownership)");
    return 0;
}
