#include "tgx_decode.h"

#include <string.h>

enum {
    STRONGHOLD_TGX_PALETTE_BANKS = 10,
    STRONGHOLD_TGX_PALETTE_SIZE = 256,
    STRONGHOLD_TGX_HEADER_SIZE = 8,
    STRONGHOLD_TGX_BYTES_PER_PIXEL = 4
};

static bool output_fits(uint32_t width, uint32_t height, size_t capacity)
{
    if (width == 0 || height == 0)
        return false;
    if ((size_t)width > SIZE_MAX / (size_t)height)
        return false;

    const size_t pixels = (size_t)width * (size_t)height;
    if (pixels > SIZE_MAX / STRONGHOLD_TGX_BYTES_PER_PIXEL)
        return false;

    return pixels * STRONGHOLD_TGX_BYTES_PER_PIXEL <= capacity;
}

static bool next_pixel(
    const uint8_t *input,
    size_t input_size,
    size_t *cursor,
    const uint16_t *palette,
    uint8_t color,
    uint8_t rgba[STRONGHOLD_TGX_BYTES_PER_PIXEL])
{
    uint16_t pixel;

    if (palette != NULL) {
        if (*cursor >= input_size)
            return false;
        const uint8_t index = input[(*cursor)++];
        const size_t palette_index =
            (size_t)color * STRONGHOLD_TGX_PALETTE_SIZE + (size_t)index;
        pixel = palette[palette_index];
    } else {
        if (input_size - *cursor < 2)
            return false;
        pixel = (uint16_t)input[*cursor] |
                ((uint16_t)input[*cursor + 1] << 8);
        *cursor += 2;
    }

    // Source TGX RGB555 literals are opaque; transparency is encoded by RLE tokens.
    rgba[0] = (uint8_t)(((pixel >> 10) & 0x1Fu) << 3);
    rgba[1] = (uint8_t)(((pixel >> 5) & 0x1Fu) << 3);
    rgba[2] = (uint8_t)((pixel & 0x1Fu) << 3);
    /* Palette entries carry their own ARGB1555 alpha bit. Unpaletted TGX
     * literals are opaque because the reference decoder forces bit 15. */
    rgba[3] = palette != NULL && (pixel & 0x8000u) == 0u ? 0u : 0xFFu;
    return true;
}

static bool put_run(
    uint8_t *rgba,
    uint32_t width,
    uint32_t height,
    uint32_t x_offset,
    uint32_t y_offset,
    uint32_t *x,
    uint32_t y,
    uint32_t count,
    const uint8_t pixel[STRONGHOLD_TGX_BYTES_PER_PIXEL])
{
    const uint64_t total_pixels = (uint64_t)width * height;
    const uint64_t start = ((uint64_t)y_offset + y) * width +
                           (uint64_t)x_offset + *x;
    if (UINT32_MAX - *x < count)
        return false;

    // The pinned MIT reference clips writes outside the image but continues
    // consuming the encoded stream. Keep the same behavior without forming
    // an out-of-range output pointer.
    if (start < total_pixels) {
        const uint64_t available = total_pixels - start;
        const uint32_t writable = available < count ? (uint32_t)available : count;
        size_t offset = (size_t)start * STRONGHOLD_TGX_BYTES_PER_PIXEL;
        for (uint32_t i = 0; i < writable; ++i) {
            memcpy(rgba + offset, pixel, STRONGHOLD_TGX_BYTES_PER_PIXEL);
            offset += STRONGHOLD_TGX_BYTES_PER_PIXEL;
        }
    }
    *x += count;
    return true;
}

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
    size_t rgba_capacity)
{
    if (input == NULL || rgba == NULL)
        return false;
    if (!output_fits(width, height, rgba_capacity))
        return false;
    if (x_offset >= width || y_offset >= height)
        return false;
    if (palette != NULL && color >= STRONGHOLD_TGX_PALETTE_BANKS)
        return false;

    const size_t required = (size_t)width * (size_t)height *
                            STRONGHOLD_TGX_BYTES_PER_PIXEL;
    memset(rgba, 0, required);

    size_t cursor = 0;
    uint32_t x = 0;
    uint32_t y = 0;

    while (cursor < input_size) {
        const uint8_t token = input[cursor++];
        const uint32_t count = (uint32_t)(token & 0x1Fu) + 1u;
        const uint8_t flag = token >> 5;
        uint8_t pixel[STRONGHOLD_TGX_BYTES_PER_PIXEL];

        switch (flag) {
        case 0: // Literal pixels; source renderer allows linear row spill.
            for (uint32_t i = 0; i < count; ++i) {
                if (!next_pixel(input, input_size, &cursor, palette, color, pixel))
                    return false;
                if (!put_run(rgba, width, height, x_offset, y_offset,
                             &x, y, 1, pixel))
                    return false;
            }
            break;

        case 1: // Transparent pixels.
            memset(pixel, 0, sizeof(pixel));
            if (!put_run(rgba, width, height, x_offset, y_offset,
                         &x, y, count, pixel))
                return false;
            break;

        case 2: // One pixel repeated count times.
            if (!next_pixel(input, input_size, &cursor, palette, color, pixel))
                return false;
            if (!put_run(rgba, width, height, x_offset, y_offset,
                         &x, y, count, pixel))
                return false;
            break;

        case 4: // End this scanline; the reference advances even past the canvas.
            if (y == UINT32_MAX)
                return false;
            ++y;
            x = 0;
            break;

        default: // Legacy/unknown token types consume exactly one color pixel.
            if (!next_pixel(input, input_size, &cursor, palette, color, pixel))
                return false;
            if (!put_run(rgba, width, height, x_offset, y_offset,
                         &x, y, 1, pixel))
                return false;
            break;
        }
    }

    return true;
}

bool stronghold_tgx_decode_rle(
    const uint8_t *input,
    size_t input_size,
    uint32_t width,
    uint32_t height,
    const uint16_t *palette,
    uint8_t color,
    uint8_t *rgba,
    size_t rgba_capacity)
{
    return stronghold_tgx_decode_rle_offset(
        input, input_size, width, height, 0, 0,
        palette, color, rgba, rgba_capacity);
}

bool stronghold_tgx_decode_file(
    const uint8_t *file_data,
    size_t file_size,
    const uint16_t *palette,
    uint8_t color,
    uint32_t *width_out,
    uint32_t *height_out,
    uint8_t *rgba,
    size_t rgba_capacity)
{
    if (file_data == NULL || file_size < STRONGHOLD_TGX_HEADER_SIZE)
        return false;

    const uint32_t width =
        (uint32_t)file_data[0] |
        ((uint32_t)file_data[1] << 8) |
        ((uint32_t)file_data[2] << 16) |
        ((uint32_t)file_data[3] << 24);
    const uint32_t height =
        (uint32_t)file_data[4] |
        ((uint32_t)file_data[5] << 8) |
        ((uint32_t)file_data[6] << 16) |
        ((uint32_t)file_data[7] << 24);

    if (!stronghold_tgx_decode_rle(
            file_data + STRONGHOLD_TGX_HEADER_SIZE,
            file_size - STRONGHOLD_TGX_HEADER_SIZE,
            width,
            height,
            palette,
            color,
            rgba,
            rgba_capacity))
        return false;

    if (width_out != NULL)
        *width_out = width;
    if (height_out != NULL)
        *height_out = height;
    return true;
}
