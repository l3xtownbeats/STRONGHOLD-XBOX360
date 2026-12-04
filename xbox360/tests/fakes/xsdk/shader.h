#ifndef STRONGHOLD_TEST_XSDK_SHADER_H
#define STRONGHOLD_TEST_XSDK_SHADER_H
#include <stdbool.h>
#include <stdint.h>
typedef struct XsdkShader { volatile uint32_t *microcode; } XsdkShader;
enum { XSDK_USAGE_POSITION=0u, XSDK_USAGE_TEXCOORD=5u,
       XSDK_VERTEX_FLOAT2=1u, XSDK_VERTEX_FLOAT3=2u,
       XSDK_COMPONENT_OWN=0u };
typedef struct {
    uint32_t usage, usage_index, format, stream, offset_bytes;
    uint8_t components[4];
    bool per_instance;
} XsdkVertexElement;
typedef int32_t NTSTATUS;
#define STATUS_SUCCESS ((NTSTATUS)0)
#ifndef NT_SUCCESS
#define NT_SUCCESS(s) ((NTSTATUS)(s) >= 0)
#endif
NTSTATUS xsdk_shader_set_vertex_layout(
    XsdkShader *, const XsdkVertexElement *, uint32_t, const uint32_t *);
#endif
