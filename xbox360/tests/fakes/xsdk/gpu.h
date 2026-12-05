#ifndef STRONGHOLD_TEST_XSDK_GPU_H
#define STRONGHOLD_TEST_XSDK_GPU_H
#include <stdint.h>
#include <stdbool.h>
#include "xsdk/kernel.h"
enum { XSDK_PRIMITIVE_TRIANGLE_LIST = 4u };
NTSTATUS xsdk_gpu_open(void);
NTSTATUS xsdk_gpu_close(void);
void xsdk_gpu_resolve(uint32_t address, uint32_t width, uint32_t height, uint32_t clear_argb);
volatile uint32_t *xsdk_gpu_alloc(uint32_t size_bytes);
void xsdk_gpu_free(volatile uint32_t *memory);
uint32_t xsdk_gpu_address(volatile const uint32_t *memory);
void xsdk_gpu_invalidate(uint32_t address, uint32_t size_bytes);
uint32_t xsdk_gpu_resolve_bytes(uint32_t width, uint32_t height);
uint32_t xsdk_gpu_fence(void);
NTSTATUS xsdk_gpu_wait(uint32_t fence, uint32_t timeout_ms);
void xsdk_gpu_set_vertices(uint32_t stream, uint32_t address, uint32_t size_bytes);
struct XsdkShader; struct XsdkTexture; struct XsdkSamplerState;
void xsdk_gpu_set_shaders(const struct XsdkShader *vertex, const struct XsdkShader *pixel);
void xsdk_gpu_set_texture(uint32_t slot, const struct XsdkTexture *texture, const struct XsdkSamplerState *sampler);
void xsdk_gpu_draw_indexed(uint32_t primitive_type, uint32_t index_address,
                           uint32_t index_count, bool indices_32_bit);
#endif
