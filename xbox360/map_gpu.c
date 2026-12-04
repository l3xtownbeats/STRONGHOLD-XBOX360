#include "map_gpu.h"

#include <limits.h>
#include <string.h>

#include "xenos_draw.h"
#include "xsdk/gpu.h"

enum {
    STRONGHOLD_MAP_GPU_VERTEX_STRIDE = 16u,
    STRONGHOLD_MAP_GPU_INDEX_STRIDE = 4u
};

static bool byte_size(uint32_t count, uint32_t stride, uint32_t *bytes)
{
    if (bytes == NULL || count == 0u || count > UINT32_MAX / stride)
        return false;
    *bytes = count * stride;
    return true;
}

bool stronghold_map_gpu_create(
    StrongholdMapGpuMesh *gpu,
    uint32_t vertex_capacity,
    uint32_t index_capacity)
{
    uint32_t vertex_bytes = 0u;
    uint32_t index_bytes = 0u;
    if (gpu == NULL || gpu->vertices != NULL || gpu->indices != NULL ||
        !byte_size(vertex_capacity, STRONGHOLD_MAP_GPU_VERTEX_STRIDE, &vertex_bytes) ||
        !byte_size(index_capacity, STRONGHOLD_MAP_GPU_INDEX_STRIDE, &index_bytes) ||
        (index_capacity % 3u) != 0u)
        return false;

    volatile uint32_t *vertices = xsdk_gpu_alloc(vertex_bytes);
    if (vertices == NULL)
        return false;
    volatile uint32_t *indices = xsdk_gpu_alloc(index_bytes);
    if (indices == NULL) {
        xsdk_gpu_free(vertices);
        return false;
    }

    const uint32_t vertex_address = xsdk_gpu_address(vertices);
    const uint32_t index_address = xsdk_gpu_address(indices);
    if (vertex_address == 0u || index_address == 0u) {
        xsdk_gpu_free(indices);
        xsdk_gpu_free(vertices);
        return false;
    }

    gpu->vertices = vertices;
    gpu->indices = indices;
    gpu->vertex_address = vertex_address;
    gpu->index_address = index_address;
    gpu->vertex_capacity = vertex_capacity;
    gpu->index_capacity = index_capacity;
    gpu->vertex_count = 0u;
    gpu->index_count = 0u;
    return true;
}

bool stronghold_map_gpu_upload(
    StrongholdMapGpuMesh *gpu,
    const StrongholdMapMeshVertex *vertices,
    uint32_t vertex_count,
    const uint32_t *indices,
    uint32_t index_count,
    uint32_t target_width,
    uint32_t target_height)
{
    if (gpu == NULL || gpu->vertices == NULL || gpu->indices == NULL ||
        vertices == NULL || indices == NULL ||
        vertex_count == 0u || index_count == 0u || (index_count % 3u) != 0u ||
        vertex_count > gpu->vertex_capacity || index_count > gpu->index_capacity ||
        target_width == 0u || target_height == 0u)
        return false;

    /* Validate the complete mesh before modifying either GPU allocation. */
    for (uint32_t i = 0u; i < vertex_count; ++i) {
        const StrongholdMapMeshVertex *v = &vertices[i];
        if (v->x != v->x || v->y != v->y || v->u != v->u || v->v != v->v ||
            v->x < 0.0f || v->x > (float)target_width ||
            v->y < 0.0f || v->y > (float)target_height ||
            v->u < 0.0f || v->u > 1.0f || v->v < 0.0f || v->v > 1.0f)
            return false;
    }
    for (uint32_t i = 0u; i < index_count; ++i) {
        if (indices[i] >= vertex_count)
            return false;
    }

    for (uint32_t i = 0u; i < vertex_count; ++i) {
        const float packed[4] = {
            (vertices[i].x * (2.0f / (float)target_width)) - 1.0f,
            1.0f - (vertices[i].y * (2.0f / (float)target_height)),
            vertices[i].u,
            vertices[i].v
        };
        uint32_t words[4];
        memcpy(words, packed, sizeof(words));
        for (uint32_t word = 0u; word < 4u; ++word)
            gpu->vertices[(size_t)i * 4u + word] = words[word];
    }
    for (uint32_t i = 0u; i < index_count; ++i)
        gpu->indices[i] = indices[i];

    uint32_t vertex_bytes = 0u;
    uint32_t index_bytes = 0u;
    if (!byte_size(vertex_count, STRONGHOLD_MAP_GPU_VERTEX_STRIDE, &vertex_bytes) ||
        !byte_size(index_count, STRONGHOLD_MAP_GPU_INDEX_STRIDE, &index_bytes))
        return false;

    xsdk_gpu_invalidate(gpu->vertex_address, vertex_bytes);
    xsdk_gpu_invalidate(gpu->index_address, index_bytes);
    gpu->vertex_count = vertex_count;
    gpu->index_count = index_count;
    return true;
}

bool stronghold_map_gpu_draw(
    const StrongholdMapGpuMesh *gpu,
    const XsdkShader *vertex_shader,
    const XsdkShader *pixel_shader,
    const XsdkTexture *texture,
    const XsdkSamplerState *sampler)
{
    if (gpu == NULL || gpu->vertices == NULL || gpu->indices == NULL ||
        vertex_shader == NULL || pixel_shader == NULL ||
        texture == NULL || sampler == NULL ||
        gpu->vertex_count == 0u || gpu->index_count == 0u ||
        gpu->vertex_count > gpu->vertex_capacity ||
        gpu->index_count > gpu->index_capacity)
        return false;

    /* The caller owns shader layout, render target and fence lifetime. */
    xsdk_gpu_set_shaders(vertex_shader, pixel_shader);
    xsdk_gpu_set_texture(0u, texture, sampler);
    xsdk_gpu_set_vertices(0u, gpu->vertex_address,
                          gpu->vertex_count * STRONGHOLD_MAP_GPU_VERTEX_STRIDE);
    return stronghold_xenos_draw_indexed(gpu->index_address, gpu->index_count, true);
}

void stronghold_map_gpu_destroy(StrongholdMapGpuMesh *gpu)
{
    if (gpu == NULL)
        return;
    if (gpu->indices != NULL)
        xsdk_gpu_free(gpu->indices);
    if (gpu->vertices != NULL)
        xsdk_gpu_free(gpu->vertices);
    memset(gpu, 0, sizeof(*gpu));
}
