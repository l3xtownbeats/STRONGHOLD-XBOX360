#ifndef STRONGHOLD_SHBE_DECODE_H
#define STRONGHOLD_SHBE_DECODE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { STRONGHOLD_SHBE_HEADER_BYTES=16, STRONGHOLD_SHBE_IMAGE_PREFIX_BYTES=8,
       STRONGHOLD_SHBE_VERSION=1, STRONGHOLD_SHBE_KIND_RGBA8=2,
       STRONGHOLD_SHBE_MAX_DIMENSION=8192 };
typedef struct { uint32_t width,height,pixel_count; size_t rgba_bytes; uint8_t *rgba; } StrongholdShbeImage;
/* Validates >4sHHII SHBE v1 RGBA8; rgba aliases file_data and is caller-owned. */
bool stronghold_shbe_decode_rgba8(uint8_t *file_data,size_t file_size,StrongholdShbeImage *image);
#endif
