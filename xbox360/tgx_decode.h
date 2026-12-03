#ifndef STRONGHOLD_TGX_DECODE_H
#define STRONGHOLD_TGX_DECODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Decodes the TGX run-length stream used by Stronghold.
// Output is tightly packed RGBA8. A non-NULL palette contains 10 banks of 256
// little-endian-decoded 15-bit RGB values; color selects the bank (0..9).
bool stronghold_tgx_decode_rle(
    const uint8_t *input,
    size_t input_size,
    uint32_t width,
    uint32_t height,
    const uint16_t *palette,
    uint8_t color,
    uint8_t *rgba,
    size_t rgba_capacity);

// Decodes an RLE stream into a canvas using Sourcehold's linear pixel addressing.
// x_offset/y_offset position the stream; runs may continue past a row boundary.
bool stronghold_tgx_decode_rle_offset(
    const uint8_t *input,
    size_t input_size,
    uint32_t width,
    uint32_t height,
    uint32_t x_offset,
    uint32_t y_offset,
    const uint16_t *palette,
    uint8_t color,
    uint8_t *rgba,
    size_t rgba_capacity);

bool stronghold_tgx_decode_file(
    const uint8_t *file_data,
    size_t file_size,
    const uint16_t *palette,
    uint8_t color,
    uint32_t *width_out,
    uint32_t *height_out,
    uint8_t *rgba,
    size_t rgba_capacity);

#endif
