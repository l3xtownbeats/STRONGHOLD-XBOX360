#include "map_decode.h"

#include <assert.h>
#include <stdint.h>

static uint8_t expand5(uint16_t value)
{
    return (uint8_t)((value << 3) | (value >> 2));
}

int main(void)
{
    uint8_t rgba[4] = {0};
    stronghold_map_rgb555_to_rgba(0x7FFFu, rgba);
    assert(rgba[0] == 255u && rgba[1] == 255u && rgba[2] == 255u && rgba[3] == 255u);
    stronghold_map_rgb555_to_rgba(0x0000u, rgba);
    assert(rgba[0] == 0u && rgba[1] == 0u && rgba[2] == 0u && rgba[3] == 255u);
    stronghold_map_rgb555_to_rgba(0x7C00u, rgba);
    assert(rgba[0] == 255u && rgba[1] == 0u && rgba[2] == 0u);
    stronghold_map_rgb555_to_rgba(0x03E0u, rgba);
    assert(rgba[0] == 0u && rgba[1] == 255u && rgba[2] == 0u);
    stronghold_map_rgb555_to_rgba(0x001Fu, rgba);
    assert(rgba[0] == 0u && rgba[1] == 0u && rgba[2] == 255u);

    /* Exhaustively prove every 5:5:5 channel matches Sourcehold bit replication. */
    for (uint32_t pixel = 0u; pixel <= 0x7FFFu; ++pixel) {
        stronghold_map_rgb555_to_rgba((uint16_t)pixel, rgba);
        assert(rgba[0] == expand5((uint16_t)((pixel >> 10) & 31u)));
        assert(rgba[1] == expand5((uint16_t)((pixel >> 5) & 31u)));
        assert(rgba[2] == expand5((uint16_t)(pixel & 31u)));
        assert(rgba[3] == 255u);
    }
    stronghold_map_rgb555_to_rgba(0u, NULL);
    return 0;
}
