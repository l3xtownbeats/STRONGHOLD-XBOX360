#include "terrain_gpu.h"
#include "xsdk/gpu.h"

#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static volatile uint32_t *allocations[2];
static uint32_t allocation_sizes[2];
static uint32_t allocation_count;
static uint32_t free_count;
static uint32_t invalidate_count;
static uint32_t draw_count;
static uint32_t draw_addresses[4];
static uint32_t draw_indices[4];
static uint32_t vertex_address;
static uint32_t vertex_bytes;
static uint32_t shader_calls;
static uint32_t texture_calls;
static uint32_t layout_calls;

volatile uint32_t *xsdk_gpu_alloc(uint32_t bytes)
{
    assert(allocation_count < 2u);
    volatile uint32_t *memory = (volatile uint32_t *)calloc(
        ((size_t)bytes + 3u) / 4u, sizeof(uint32_t));
    assert(memory != 0);
    allocations[allocation_count] = memory;
    allocation_sizes[allocation_count] = bytes;
    ++allocation_count;
    return memory;
}

void xsdk_gpu_free(volatile uint32_t *memory)
{
    free((void *)memory);
    ++free_count;
}

uint32_t xsdk_gpu_address(volatile const uint32_t *memory)
{
    if (memory == allocations[0])
        return 0x10000u;
    if (memory == allocations[1])
        return 0x20000u;
    return 0u;
}

void xsdk_gpu_invalidate(uint32_t address, uint32_t bytes)
{
    assert((address == 0x10000u && bytes <= allocation_sizes[0]) ||
           (address == 0x20000u && bytes <= allocation_sizes[1]));
    ++invalidate_count;
}

void xsdk_gpu_set_vertices(uint32_t stream, uint32_t address, uint32_t bytes)
{
    assert(stream == 0u);
    vertex_address = address;
    vertex_bytes = bytes;
}

NTSTATUS xsdk_shader_set_vertex_layout(
    XsdkShader *shader, const XsdkVertexElement *elements,
    uint32_t element_count, const uint32_t *stream_strides)
{
    assert(shader != 0 && shader->microcode != 0 && elements != 0);
    assert(element_count == 2u && stream_strides[0] == 20u);
    assert(elements[0].usage == XSDK_USAGE_POSITION && elements[0].format == XSDK_VERTEX_FLOAT3);
    assert(elements[1].usage == XSDK_USAGE_TEXCOORD && elements[1].format == XSDK_VERTEX_FLOAT2);
    assert(elements[0].offset_bytes == 0u && elements[1].offset_bytes == 12u);
    ++layout_calls;
    return STATUS_SUCCESS;
}

void xsdk_gpu_set_shaders(const XsdkShader *vertex, const XsdkShader *pixel)
{
    assert(vertex != 0 && pixel != 0);
    ++shader_calls;
}

void xsdk_gpu_set_texture(
    uint32_t slot,
    const XsdkTexture *texture,
    const XsdkSamplerState *sampler)
{
    assert(slot == 0u && texture != 0 && sampler != 0);
    ++texture_calls;
}

void xsdk_gpu_draw_indexed(
    uint32_t primitive,
    uint32_t address,
    uint32_t count,
    bool indices_32_bit)
{
    assert(primitive == XSDK_PRIMITIVE_TRIANGLE_LIST);
    assert(indices_32_bit);
    assert(draw_count < 4u);
    draw_addresses[draw_count] = address;
    draw_indices[draw_count] = count;
    ++draw_count;
}

static float read_gpu_float(volatile uint32_t word)
{
    float value = 0.0f;
    uint32_t bits = word;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static void near(float actual, float expected)
{
    assert(actual > expected - 0.0001f);
    assert(actual < expected + 0.0001f);
}

int main(void)
{
    StrongholdTerrainGpuMesh gpu = { 0 };
    assert(!stronghold_terrain_gpu_create(&gpu, 0u, 3u));
    assert(!stronghold_terrain_gpu_create(&gpu, UINT32_MAX, 3u));
    assert(stronghold_terrain_gpu_create(&gpu, 3u, 65538u));
    assert(allocation_count == 2u);
    assert(gpu.vertex_address == 0x10000u && gpu.index_address == 0x20000u);
    assert(allocation_sizes[0] == 60u);
    assert(allocation_sizes[1] == 65538u * 4u);

    const StrongholdTerrainVertex vertices[3] = {
        { 0, 0, 0, 0u, 0u },
        { 1280, 0, 0, 65535u, 0u },
        { 640, 720, 72, 32768u, 65535u }
    };
    const uint32_t good_indices[3] = { 0u, 1u, 2u };
    const uint32_t bad_indices[3] = { 0u, 1u, 3u };

    assert(!stronghold_terrain_gpu_upload(
        &gpu, vertices, 3u, bad_indices, 3u, 1280u, 720u));
    assert(gpu.vertex_count == 0u && gpu.index_count == 0u);
    assert(invalidate_count == 0u);

    assert(!stronghold_terrain_gpu_upload(
        &gpu, vertices, 3u, good_indices, 3u, 32u, 720u));
    assert(stronghold_terrain_gpu_upload(
        &gpu, vertices, 3u, good_indices, 3u, 1280u, 720u));
    assert(gpu.vertex_count == 3u && gpu.index_count == 3u);
    assert(invalidate_count == 2u);
    near(read_gpu_float(gpu.vertices[0]), -1.0f);
    near(read_gpu_float(gpu.vertices[1]), 1.0f);
    near(read_gpu_float(gpu.vertices[2]), 0.0f);
    near(read_gpu_float(gpu.vertices[3]), 0.0f);
    near(read_gpu_float(gpu.vertices[4]), 0.0f);
    near(read_gpu_float(gpu.vertices[5]), 1.0f);
    near(read_gpu_float(gpu.vertices[6]), 1.0f);
    near(read_gpu_float(gpu.vertices[9]), 1.0f);
    /* Height 72 shifts the third vertex upward by 72 screen pixels. */
    near(read_gpu_float(gpu.vertices[11]), -0.8f);
    near(read_gpu_float(gpu.vertices[13]), 32768.0f / 65535.0f);
    near(read_gpu_float(gpu.vertices[14]), 1.0f);
    assert(gpu.indices[0] == 0u && gpu.indices[1] == 1u && gpu.indices[2] == 2u);

    uint32_t vertex_microcode = 1u;
    XsdkShader vertex_shader = { &vertex_microcode };
    XsdkShader pixel_shader = { 0 };
    XsdkTexture texture = { 0 };
    XsdkSamplerState sampler = { 0 };
    assert(!stronghold_terrain_gpu_draw(
        &gpu, &vertex_shader, &pixel_shader, &texture, &sampler));
    assert(stronghold_terrain_gpu_prepare_shader(&gpu, &vertex_shader));
    assert(!stronghold_terrain_gpu_prepare_shader(&gpu, &vertex_shader));
    assert(layout_calls == 1u);
    assert(stronghold_terrain_gpu_draw(
        &gpu, &vertex_shader, &pixel_shader, &texture, &sampler));
    assert(shader_calls == 1u && texture_calls == 1u);
    assert(vertex_address == 0x10000u && vertex_bytes == 60u);
    assert(draw_count == 1u && draw_addresses[0] == 0x20000u &&
           draw_indices[0] == 3u);

    uint32_t *large_indices = (uint32_t *)malloc(65538u * sizeof(uint32_t));
    assert(large_indices != 0);
    for (uint32_t i = 0u; i < 65538u; ++i)
        large_indices[i] = i % 3u;
    assert(stronghold_terrain_gpu_upload(
        &gpu, vertices, 3u, large_indices, 65538u, 1280u, 720u));
    assert(stronghold_terrain_gpu_draw(
        &gpu, &vertex_shader, &pixel_shader, &texture, &sampler));
    assert(draw_count == 3u);
    assert(draw_indices[1] == 65535u);
    assert(draw_addresses[1] == 0x20000u);
    assert(draw_indices[2] == 3u);
    assert(draw_addresses[2] == 0x20000u + 65535u * 4u);

    free(large_indices);
    stronghold_terrain_gpu_destroy(&gpu);
    assert(free_count == 2u);
    assert(gpu.vertices == 0 && gpu.indices == 0);
    return 0;
}
