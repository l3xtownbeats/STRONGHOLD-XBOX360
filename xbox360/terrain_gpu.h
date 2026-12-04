#ifndef STRONGHOLD_TERRAIN_GPU_H
#define STRONGHOLD_TERRAIN_GPU_H

#include <stdbool.h>
#include <stdint.h>

#include "terrain_mesh.h"
#include "xsdk/shader.h"
#include "xsdk/texture.h"

typedef struct {
    volatile uint32_t *vertices;
    volatile uint32_t *indices;
    uint32_t vertex_address;
    uint32_t index_address;
    uint32_t vertex_capacity;
    uint32_t index_capacity;
    uint32_t vertex_count;
    uint32_t index_count;
    bool vertex_layout_ready;
} StrongholdTerrainGpuMesh;

/* Allocate one persistent FLOAT3+FLOAT2 vertex stream and one index buffer. */
bool stronghold_terrain_gpu_create(
    StrongholdTerrainGpuMesh *gpu,
    uint32_t vertex_capacity,
    uint32_t index_capacity);

/*
 * Upload validated CPU terrain directly to persistent Xenos buffers.
 * Source x/y are projected screen coordinates; positive z raises the vertex
 * on screen. target_width/height are the Xenos render-target dimensions.
 */
bool stronghold_terrain_gpu_upload(
    StrongholdTerrainGpuMesh *gpu,
    const StrongholdTerrainVertex *vertices,
    uint32_t vertex_count,
    const uint32_t *indices,
    uint32_t index_count,
    uint32_t target_width,
    uint32_t target_height);

/* Patch the Xenos fetch declaration once after loading the vertex shader. */
bool stronghold_terrain_gpu_prepare_shader(StrongholdTerrainGpuMesh *gpu, XsdkShader *vertex_shader);

/* Draw with a prepared FLOAT3 position / FLOAT2 UV shader and point sampler. */
bool stronghold_terrain_gpu_draw(
    const StrongholdTerrainGpuMesh *gpu,
    const XsdkShader *vertex_shader,
    const XsdkShader *pixel_shader,
    const XsdkTexture *texture,
    const XsdkSamplerState *sampler);

void stronghold_terrain_gpu_destroy(StrongholdTerrainGpuMesh *gpu);

#endif
