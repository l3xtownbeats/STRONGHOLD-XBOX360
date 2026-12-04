#ifndef STRONGHOLD_MAP_GPU_H
#define STRONGHOLD_MAP_GPU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "map_mesh.h"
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
} StrongholdMapGpuMesh;

/* Allocate persistent Xenos buffers once; capacities are in elements. */
bool stronghold_map_gpu_create(
    StrongholdMapGpuMesh *gpu,
    uint32_t vertex_capacity,
    uint32_t index_capacity);

/* Transform pixel-space CPU mesh positions to NDC and upload BE index data. */
bool stronghold_map_gpu_upload(
    StrongholdMapGpuMesh *gpu,
    const StrongholdMapMeshVertex *vertices,
    uint32_t vertex_count,
    const uint32_t *indices,
    uint32_t index_count,
    uint32_t target_width,
    uint32_t target_height);

/* Submit complete triangle-list packets (XSDK limit: 65,535 indices). */
bool stronghold_map_gpu_draw(
    const StrongholdMapGpuMesh *gpu,
    const XsdkShader *vertex_shader,
    const XsdkShader *pixel_shader,
    const XsdkTexture *texture,
    const XsdkSamplerState *sampler);

/* Call only after the last GPU fence using these buffers has completed. */
void stronghold_map_gpu_destroy(StrongholdMapGpuMesh *gpu);

#endif
