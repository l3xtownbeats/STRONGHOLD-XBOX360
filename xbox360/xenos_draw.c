#include "xenos_draw.h"
#include "xsdk/gpu.h"

bool stronghold_xenos_draw_indexed(uint32_t index_address, uint32_t total_indices, bool indices_32_bit)
{
    if (index_address == 0u || total_indices == 0u ||
        total_indices > STRONGHOLD_XENOS_MAX_DRAW_INDICES ||
        (total_indices % 3u) != 0u ||
        (indices_32_bit && (index_address & 3u) != 0u) ||
        (!indices_32_bit && (index_address & 1u) != 0u))
        return false;

    xsdk_gpu_draw_indexed(XSDK_PRIMITIVE_TRIANGLE_LIST, index_address,
                          total_indices, indices_32_bit);
    return true;
}
