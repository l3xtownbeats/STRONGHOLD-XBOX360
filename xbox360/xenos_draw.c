#include "xenos_draw.h"
#include "xsdk/gpu.h"

bool stronghold_xenos_draw_indexed(
    uint32_t index_address,
    uint32_t total_indices,
    bool indices_32_bit)
{
    const uint32_t index_bytes = indices_32_bit ? 4u : 2u;
    if (index_address == 0u || total_indices == 0u ||
        (total_indices % 3u) != 0u ||
        total_indices > UINT32_MAX / index_bytes ||
        (indices_32_bit && (index_address & 3u) != 0u) ||
        (!indices_32_bit && (index_address & 1u) != 0u))
        return false;

    const uint32_t total_bytes = total_indices * index_bytes;
    if (index_address > UINT32_MAX - total_bytes)
        return false;

    uint32_t first_index = 0u;
    while (first_index < total_indices) {
        uint32_t batch_count = 0u;
        if (!stronghold_xenos_index_batch(
                total_indices, first_index, &batch_count))
            return false;

        const uint32_t byte_offset = first_index * index_bytes;
        xsdk_gpu_draw_indexed(
            XSDK_PRIMITIVE_TRIANGLE_LIST,
            index_address + byte_offset,
            batch_count,
            indices_32_bit);
        first_index += batch_count;
    }
    return true;
}
