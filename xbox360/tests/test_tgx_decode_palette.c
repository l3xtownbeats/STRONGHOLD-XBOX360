#include "tgx_decode.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
    PALETTE_BANKS = 10,
    PALETTE_COLORS = 256,
    OUTPUT_WIDTH = 5,
    OUTPUT_HEIGHT = 1,
    OUTPUT_BYTES = OUTPUT_WIDTH * OUTPUT_HEIGHT * 4
};

int main(void)
{
    uint16_t palette[PALETTE_BANKS * PALETTE_COLORS] = {0};
    uint8_t rgba[OUTPUT_BYTES];

    /* Bank 0 differs deliberately; header bank 9 must be selected. */
    palette[0 * PALETTE_COLORS + 3] = 0x83E0u;
    palette[9 * PALETTE_COLORS + 3] = 0xFC00u;
    palette[9 * PALETTE_COLORS + 255] = 0x83E0u;
    palette[9 * PALETTE_COLORS + 7] = 0x801Fu;
    palette[9 * PALETTE_COLORS + 9] = 0xFFFFu;
    palette[9 * PALETTE_COLORS + 11] = 0x7C00u; /* red, alpha bit clear */

    /*
     * type 0: index 3 -> opaque red
     * type 2: index 255 repeated twice -> opaque green x2
     * legacy type 3: index 7 -> opaque blue
     * newline, then a valid legacy pixel beyond the one-row canvas (clipped)
     */
    static const uint8_t encoded[] = {
        4u, 0u, 0u, 0u, 1u, 0u, 0u, 0u,
        0x00u, 3u,
        0x41u, 255u,
        0x60u, 7u,
        0x60u, 11u,
        0x80u,
        0x60u, 9u
    };
    static const uint8_t expected[OUTPUT_BYTES] = {
        248u, 0u, 0u, 255u,
        0u, 248u, 0u, 255u,
        0u, 248u, 0u, 255u,
        0u, 0u, 248u, 255u,
        248u, 0u, 0u, 0u
    };

    memset(rgba, 0xA5, sizeof(rgba));
    if (!stronghold_tgx_decode_file(
            encoded, sizeof(encoded), palette, 9u,
            NULL, NULL, rgba, sizeof(rgba))) {
        fputs("TGX palette decoder rejected a valid indexed stream\n", stderr);
        return 1;
    }
    if (memcmp(rgba, expected, sizeof(expected)) != 0) {
        fputs("TGX palette decoder pixel mismatch\n", stderr);
        return 2;
    }
    if (stronghold_tgx_decode_file(
            encoded, sizeof(encoded), palette, 10u,
            NULL, NULL, rgba, sizeof(rgba))) {
        fputs("TGX palette decoder accepted an out-of-range palette bank\n", stderr);
        return 3;
    }

    puts("TGX_PALETTE_HOST_TEST_PASS bank=9 indexed=4 legacy=2 palette_alpha=preserved trailing_clip=1 invalid_bank=reject");
    return 0;
}
