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
static uint32_t draw_addresses[16];
static uint32_t draw_indices[16];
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
    assert(elements[0].usage == XSDK_USAGE_POSITION &&
           elements[0].format == XSDK_VERTEX_FLOAT3);
    assert(elements[1].usage == XSDK_USAGE_TEXCOORD &&
           elements[1].format == XSDK_VERTEX_FLOAT2);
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
    assert(draw_count < 16u);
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
    enum {
        EXPECTED_VERTEX_BYTES = STRONGHOLD_TERRAIN_VERTEX_COUNT * 20u,
        EXPECTED_INDEX_BYTES = STRONGHOLD_TERRAIN_INDEX_COUNT * 4u,
        EXPECTED_DRAW_BATCHES = 8u,
        MAX_DRAW_INDICES = 65535u,
        EXPECTED_LAST_BATCH = STRONGHOLD_TERRAIN_INDEX_COUNT -
            7u * MAX_DRAW_INDICES
    };

    StrongholdTerrainGpuMesh gpu = { 0 };
    assert(!stronghold_terrain_gpu_create(&gpu, 0u, 3u));
    assert(!stronghold_terrain_gpu_create(&gpu, UINT32_MAX, 3u));

    const uint32_t vertex_count = STRONGHOLD_TERRAIN_VERTEX_COUNT;
    const uint32_t index_count = STRONGHOLD_TERRAIN_INDEX_COUNT;
    StrongholdTerrainVertex *vertices = (StrongholdTerrainVertex *)malloc(
        (size_t)vertex_count * sizeof(*vertices));
    uint32_t *indices = (uint32_t *)malloc((size_t)index_count * sizeof(*indices));
    assert(vertices != 0 && indices != 0);

    for (uint32_t i = 0u; i < vertex_count; ++i) {
        vertices[i] = (StrongholdTerrainVertex){
            640, 360, 0,
            (uint16_t)(i & 0xFFFFu),
            (uint16_t)((i * 3u) & 0xFFFFu)
        };
    }
    vertices[0] = (StrongholdTerrainVertex){ 0, 0, 0, 0u, 0u };
    vertices[1] = (StrongholdTerrainVertex){ 1280, 0, 0, 65535u, 0u };
    vertices[2] = (StrongholdTerrainVertex){ 640, 720, 72, 32768u, 65535u };

    for (uint32_t i = 0u; i < index_count; ++i)
        indices[i] = i % vertex_count;
    indices[index_count - 1u] = vertex_count - 1u;

    assert(stronghold_terrain_gpu_create(&gpu, vertex_count, index_count));
    assert(allocation_count == 2u);
    assert(gpu.vertex_address == 0x10000u && gpu.index_address == 0x20000u);
    assert(allocation_sizes[0] == EXPECTED_VERTEX_BYTES);
    assert(allocation_sizes[1] == EXPECTED_INDEX_BYTES);
    assert(gpu.vertex_capacity == vertex_count && gpu.index_capacity == index_count);

    /* The complete index range is checked before either GPU buffer is touched. */
    indices[index_count - 1u] = vertex_count;
    assert(!stronghold_terrain_gpu_upload(
        &gpu, vertices, vertex_count, indices, index_count, 1280u, 720u));
    assert(gpu.vertex_count == 0u && gpu.index_count == 0u);
    assert(invalidate_count == 0u);
    indices[index_count - 1u] = vertex_count - 1u;

    assert(!stronghold_terrain_gpu_upload(
        &gpu, vertices, vertex_count, indices, index_count, 32u, 720u));
    assert(stronghold_terrain_gpu_upload(
        &gpu, vertices, vertex_count, indices, index_count, 1280u, 720u));
    assert(gpu.vertex_count == vertex_count && gpu.index_count == index_count);
    assert(invalidate_count == 2u);

    /* FLOAT3 position + FLOAT2 UV, 20-byte stride, clip-space projection. */
    near(read_gpu_float(gpu.vertices[0]), -1.0f);
    near(read_gpu_float(gpu.vertices[1]), 1.0f);
    near(read_gpu_float(gpu.vertices[2]), 0.0f);
    near(read_gpu_float(gpu.vertices[3]), 0.0f);
    near(read_gpu_float(gpu.vertices[4]), 0.0f);
    near(read_gpu_float(gpu.vertices[5]), 1.0f);
    near(read_gpu_float(gpu.vertices[6]), 1.0f);
    near(read_gpu_float(gpu.vertices[9]), 0.0f);
    /* Height 72 shifts the third vertex upward by 72 screen pixels. */
    near(read_gpu_float(gpu.vertices[11]), -0.8f);
    near(read_gpu_float(gpu.vertices[13]), 32768.0f / 65535.0f);
    near(read_gpu_float(gpu.vertices[14]), 1.0f);
    assert(gpu.indices[0] == 0u && gpu.indices[1] == 1u && gpu.indices[2] == 2u);
    assert(gpu.indices[index_count - 1u] == vertex_count - 1u);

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
    assert(vertex_address == 0x10000u && vertex_bytes == EXPECTED_VERTEX_BYTES);

    /* 482,400 indices must be submitted as seven full packets and one tail. */
    assert(draw_count == EXPECTED_DRAW_BATCHES);
    for (uint32_t i = 0u; i < 7u; ++i) {
        assert(draw_indices[i] == MAX_DRAW_INDICES);
        assert(draw_addresses[i] == 0x20000u + i * MAX_DRAW_INDICES * 4u);
    }
    assert(draw_indices[7] == EXPECTED_LAST_BATCH);
    assert(draw_indices[7] == 23655u);
    assert(draw_addresses[7] == 0x20000u + 7u * MAX_DRAW_INDICES * 4u);

    stronghold_terrain_gpu_destroy(&gpu);
    assert(free_count == 2u);
    assert(gpu.vertices == 0 && gpu.indices == 0);
    free(indices);
    free(vertices);
    return 0;
}
