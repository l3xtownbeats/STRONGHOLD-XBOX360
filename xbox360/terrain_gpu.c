#include "terrain_gpu.h"

#include <float.h>
#include <limits.h>
#include <string.h>

#include "terrain_xenos.h"
#include "xenos_draw.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"

enum {
    STRONGHOLD_TERRAIN_GPU_VERTEX_STRIDE = 20u,
    STRONGHOLD_TERRAIN_GPU_INDEX_STRIDE = 4u
};

_Static_assert(sizeof(StrongholdXenosTerrainVertex) == 20u,
               "Xenos terrain input must be FLOAT3+FLOAT2");

static bool byte_size(uint32_t count, uint32_t stride, uint32_t *bytes)
{
    if (bytes == 0 || count == 0u || count > UINT32_MAX / stride)
        return false;
    *bytes = count * stride;
    return true;
}

static bool project_vertex(
    const StrongholdTerrainVertex *source,
    uint32_t target_width,
    uint32_t target_height,
    StrongholdXenosTerrainVertex *result)
{
    if (source == 0 || result == 0 ||
        target_width < 64u || target_height < 64u ||
        target_width > 4096u || target_height > 4096u)
        return false;

    const float width = (float)target_width;
    const float height = (float)target_height;
    const float screen_x = (float)source->x;
    const float screen_y = (float)source->y - (float)source->z;

    StrongholdXenosTerrainVertex candidate = {
        .x = screen_x * (2.0f / width) - 1.0f,
        .y = 1.0f - screen_y * (2.0f / height),
        .z = 0.0f,
        .u = (float)source->u / 65535.0f,
        .v = (float)source->v / 65535.0f
    };

    if (candidate.x != candidate.x || candidate.y != candidate.y ||
        candidate.u != candidate.u || candidate.v != candidate.v ||
        candidate.x > FLT_MAX || candidate.x < -FLT_MAX ||
        candidate.y > FLT_MAX || candidate.y < -FLT_MAX ||
        candidate.u < 0.0f || candidate.u > 1.0f ||
        candidate.v < 0.0f || candidate.v > 1.0f)
        return false;

    *result = candidate;
    return true;
}

bool stronghold_terrain_gpu_create(
    StrongholdTerrainGpuMesh *gpu,
    uint32_t vertex_capacity,
    uint32_t index_capacity)
{
    uint32_t vertex_bytes = 0u;
    uint32_t index_bytes = 0u;
    if (gpu == 0 || gpu->vertices != 0 || gpu->indices != 0 ||
        !byte_size(vertex_capacity, STRONGHOLD_TERRAIN_GPU_VERTEX_STRIDE,
                   &vertex_bytes) ||
        !byte_size(index_capacity, STRONGHOLD_TERRAIN_GPU_INDEX_STRIDE,
                   &index_bytes) ||
        (index_capacity % 3u) != 0u)
        return false;

    volatile uint32_t *vertices = xsdk_gpu_alloc(vertex_bytes);
    if (vertices == 0)
        return false;
    volatile uint32_t *indices = xsdk_gpu_alloc(index_bytes);
    if (indices == 0) {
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

bool stronghold_terrain_gpu_upload(
    StrongholdTerrainGpuMesh *gpu,
    const StrongholdTerrainVertex *vertices,
    uint32_t vertex_count,
    const uint32_t *indices,
    uint32_t index_count,
    uint32_t target_width,
    uint32_t target_height)
{
    uint32_t vertex_bytes = 0u;
    uint32_t index_bytes = 0u;
    if (gpu == 0 || gpu->vertices == 0 || gpu->indices == 0 ||
        gpu->vertex_address == 0u || gpu->index_address == 0u ||
        vertices == 0 || indices == 0 ||
        vertex_count == 0u || index_count == 0u || (index_count % 3u) != 0u ||
        vertex_count > gpu->vertex_capacity || index_count > gpu->index_capacity ||
        !byte_size(vertex_count, STRONGHOLD_TERRAIN_GPU_VERTEX_STRIDE,
                   &vertex_bytes) ||
        !byte_size(index_count, STRONGHOLD_TERRAIN_GPU_INDEX_STRIDE,
                   &index_bytes) ||
        target_width < 64u || target_height < 64u ||
        target_width > 4096u || target_height > 4096u)
        return false;

    /* Preflight every vertex and index before touching either GPU allocation. */
    for (uint32_t i = 0u; i < vertex_count; ++i) {
        StrongholdXenosTerrainVertex projected;
        if (!project_vertex(&vertices[i], target_width, target_height, &projected))
            return false;
    }
    for (uint32_t i = 0u; i < index_count; ++i) {
        if (indices[i] >= vertex_count)
            return false;
    }

    for (uint32_t i = 0u; i < vertex_count; ++i) {
        StrongholdXenosTerrainVertex projected;
        uint32_t words[5];
        (void)project_vertex(&vertices[i], target_width, target_height, &projected);
        memcpy(words, &projected, sizeof(words));
        for (uint32_t word = 0u; word < 5u; ++word)
            gpu->vertices[(size_t)i * 5u + word] = words[word];
    }
    for (uint32_t i = 0u; i < index_count; ++i)
        gpu->indices[i] = indices[i];

    xsdk_gpu_invalidate(gpu->vertex_address, vertex_bytes);
    xsdk_gpu_invalidate(gpu->index_address, index_bytes);
    gpu->vertex_count = vertex_count;
    gpu->index_count = index_count;
    return true;
}

bool stronghold_terrain_gpu_prepare_shader(
    StrongholdTerrainGpuMesh *gpu,
    XsdkShader *vertex_shader)
{
    if (gpu == 0 || gpu->vertices == 0 || vertex_shader == 0 ||
        vertex_shader->microcode == 0 || gpu->vertex_layout_ready)
        return false;

    static const XsdkVertexElement elements[2] = {
        { .usage = XSDK_USAGE_POSITION, .usage_index = 0u,
          .format = XSDK_VERTEX_FLOAT3, .stream = 0u, .offset_bytes = 0u,
          .components = { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN,
                          XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN },
          .per_instance = false },
        { .usage = XSDK_USAGE_TEXCOORD, .usage_index = 0u,
          .format = XSDK_VERTEX_FLOAT2, .stream = 0u, .offset_bytes = 12u,
          .components = { XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN,
                          XSDK_COMPONENT_OWN, XSDK_COMPONENT_OWN },
          .per_instance = false }
    };
    static const uint32_t stream_strides[1] = {
        STRONGHOLD_TERRAIN_GPU_VERTEX_STRIDE
    };

    if (!NT_SUCCESS(xsdk_shader_set_vertex_layout(
            vertex_shader, elements, 2u, stream_strides)))
        return false;

    gpu->vertex_layout_ready = true;
    return true;
}

bool stronghold_terrain_gpu_draw(
    const StrongholdTerrainGpuMesh *gpu,
    const XsdkShader *vertex_shader,
    const XsdkShader *pixel_shader,
    const XsdkTexture *texture,
    const XsdkSamplerState *sampler)
{
    if (gpu == 0 || gpu->vertices == 0 || gpu->indices == 0 ||
        vertex_shader == 0 || pixel_shader == 0 ||
        texture == 0 || sampler == 0 ||
        gpu->vertex_count == 0u || gpu->index_count == 0u ||
        !gpu->vertex_layout_ready ||
        gpu->vertex_count > gpu->vertex_capacity ||
        gpu->index_count > gpu->index_capacity ||
        gpu->vertex_count > UINT32_MAX / STRONGHOLD_TERRAIN_GPU_VERTEX_STRIDE)
        return false;

    xsdk_gpu_set_shaders(vertex_shader, pixel_shader);
    xsdk_gpu_set_texture(0u, texture, sampler);
    xsdk_gpu_set_vertices(
        0u, gpu->vertex_address,
        gpu->vertex_count * STRONGHOLD_TERRAIN_GPU_VERTEX_STRIDE);
    return stronghold_xenos_draw_indexed(gpu->index_address, gpu->index_count, true);
}

void stronghold_terrain_gpu_destroy(StrongholdTerrainGpuMesh *gpu)
{
    if (gpu == 0)
        return;
    if (gpu->indices != 0)
        xsdk_gpu_free(gpu->indices);
    if (gpu->vertices != 0)
        xsdk_gpu_free(gpu->vertices);
    memset(gpu, 0, sizeof(*gpu));
}
