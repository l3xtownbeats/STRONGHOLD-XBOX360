#ifndef STRONGHOLD_TEST_XSDK_GPU_H
#define STRONGHOLD_TEST_XSDK_GPU_H
#include <stdbool.h>
#include <stdint.h>
enum { XSDK_PRIMITIVE_TRIANGLE_LIST = 4u };
void xsdk_gpu_draw_indexed(uint32_t primitive_type, uint32_t index_address,
                           uint32_t index_count, bool indices_32_bit);
#endif
