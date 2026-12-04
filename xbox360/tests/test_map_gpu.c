#include "map_gpu.h"
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

static volatile uint32_t *allocations[2];
static uint32_t alloc_sizes[2], alloc_count, frees, invalidates, draw_calls;
static uint32_t draw_addresses[4], draw_counts[4], vertex_addr, vertex_bytes;\nstatic uint32_t shader_calls, texture_calls, texture_slot;\nstatic const XsdkTexture *bound_texture;\nstatic const XsdkSamplerState *bound_sampler;
volatile uint32_t *xsdk_gpu_alloc(uint32_t bytes) {
    assert(alloc_count < 2u);
    uint32_t *p=(uint32_t*)calloc((bytes+3u)/4u,sizeof(uint32_t));
    assert(p); allocations[alloc_count]=p; alloc_sizes[alloc_count]=bytes;
    ++alloc_count; return p;
}
void xsdk_gpu_free(volatile uint32_t *p) { free((void*)p); ++frees; }
uint32_t xsdk_gpu_address(volatile const uint32_t *p) {
    return p==allocations[0] ? 0x10000u : 0x20000u;
}
void xsdk_gpu_invalidate(uint32_t a,uint32_t n) {
    assert((a==0x10000u && n<=alloc_sizes[0]) || (a==0x20000u && n<=alloc_sizes[1]));
    ++invalidates;
}
void xsdk_gpu_set_vertices(uint32_t stream,uint32_t address,uint32_t bytes) {
    assert(stream==0u); vertex_addr=address; vertex_bytes=bytes;
}
void xsdk_gpu_set_shaders(const XsdkShader *v,const XsdkShader *p) { assert(v && p); ++shader_calls; }\nvoid xsdk_gpu_set_texture(uint32_t slot,const XsdkTexture *t,const XsdkSamplerState *s) { texture_slot=slot; bound_texture=t; bound_sampler=s; ++texture_calls; }\nvoid xsdk_gpu_draw_indexed(uint32_t p,uint32_t a,uint32_t n,bool b) {
    assert(p==4u && b && draw_calls<4u);
    draw_addresses[draw_calls]=a; draw_counts[draw_calls]=n; ++draw_calls;
}
int main(void) {
    StrongholdMapGpuMesh gpu={0};
    assert(!stronghold_map_gpu_create(&gpu,0u,6u));
    assert(stronghold_map_gpu_create(&gpu,4u,6u));
    assert(alloc_count==2u && gpu.vertex_address==0x10000u && gpu.index_address==0x20000u);
    const StrongholdMapMeshVertex v[4]={
        {0.0f,0.0f,0.0f,0.0f},{100.0f,0.0f,1.0f,0.0f},
        {100.0f,100.0f,1.0f,1.0f},{0.0f,100.0f,0.0f,1.0f}
    };
    const uint32_t ix[6]={0u,1u,2u,0u,2u,3u};
    assert(!stronghold_map_gpu_upload(&gpu,v,4u,ix,5u,100u,100u));
    uint32_t bad[6]={0u,1u,4u,0u,2u,3u};
    assert(!stronghold_map_gpu_upload(&gpu,v,4u,bad,6u,100u,100u));
    assert(stronghold_map_gpu_upload(&gpu,v,4u,ix,6u,100u,100u));
    assert(invalidates==2u && gpu.vertex_count==4u && gpu.index_count==6u);
    assert(gpu.vertices[0]==0xBF800000u && gpu.vertices[1]==0x3F800000u);
    assert(gpu.vertices[4]==0x3F800000u && gpu.vertices[5]==0x3F800000u);
    assert(gpu.indices[0]==0u && gpu.indices[1]==1u && gpu.indices[5]==3u);
    XsdkShader vs={0}, ps={0}; XsdkTexture tex={0}; XsdkSamplerState sampler={0};\n    assert(stronghold_map_gpu_draw(&gpu,&vs,&ps,&tex,&sampler));\n    assert(shader_calls==1u && texture_calls==1u && texture_slot==0u);\n    assert(bound_texture==&tex && bound_sampler==&sampler);
    assert(vertex_addr==0x10000u && vertex_bytes==64u);
    assert(draw_calls==1u && draw_addresses[0]==0x20000u && draw_counts[0]==6u);
    stronghold_map_gpu_destroy(&gpu);
    assert(frees==2u && gpu.vertices==NULL && gpu.indices==NULL);
    return 0;
}
