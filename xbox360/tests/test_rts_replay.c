#include "rts_input.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static uint32_t next_random(uint32_t *seed)
{
    uint32_t value = *seed;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *seed = value;
    return value;
}

static int16_t signed_axis(uint32_t bits)
{
    int32_t value = (int32_t)(bits & 0xFFFFu);
    if (value >= 32768)
        value -= 65536;
    return (int16_t)value;
}

static void hash_u32(uint64_t *hash, uint32_t value)
{
    for (unsigned byte = 0u; byte < 4u; ++byte) {
        *hash ^= (uint8_t)(value >> (byte * 8u));
        *hash *= UINT64_C(1099511628211);
    }
}

static uint64_t run_fixed_seed_replay(void)
{
    uint32_t seed = 12345u;
    uint64_t hash = UINT64_C(14695981039346656037);
    StrongholdRtsInputState state;
    stronghold_rts_input_init(&state, 0, 0,
        200 * 32 * 65536, 200 * 32 * 65536);

    for (uint32_t tick = 0u; tick < 512u; ++tick) {
        const uint32_t r0 = next_random(&seed);
        const uint32_t r1 = next_random(&seed);
        const uint32_t r2 = next_random(&seed);
        const uint32_t buttons_mask =
            STRONGHOLD_RTS_BUTTON_A | STRONGHOLD_RTS_BUTTON_B |
            STRONGHOLD_RTS_BUTTON_X | STRONGHOLD_RTS_BUTTON_Y |
            STRONGHOLD_RTS_BUTTON_LB | STRONGHOLD_RTS_BUTTON_RB |
            STRONGHOLD_RTS_BUTTON_UP | STRONGHOLD_RTS_BUTTON_DOWN |
            STRONGHOLD_RTS_BUTTON_LEFT | STRONGHOLD_RTS_BUTTON_RIGHT |
            STRONGHOLD_RTS_BUTTON_BACK | STRONGHOLD_RTS_BUTTON_START;
        StrongholdRtsPadSample sample = {
            .left_x = signed_axis(r0),
            .left_y = signed_axis(r0 >> 16),
            .right_x = signed_axis(r1),
            .right_y = signed_axis(r1 >> 16),
            .buttons = r2 & buttons_mask,
            .left_trigger = (uint8_t)(r0 >> 24),
            .right_trigger = (uint8_t)(r1 >> 24)
        };
        StrongholdRtsInputOutput output;
        stronghold_rts_input_update(
            &state, &sample, 16667u, 640 * 65536, 512 * 65536, &output);

        hash_u32(&hash, output.actions);
        hash_u32(&hash, output.pressed);
        hash_u32(&hash, (uint32_t)state.mode);
        hash_u32(&hash, (uint32_t)state.category);
        hash_u32(&hash, (uint32_t)state.selected_group);
        hash_u32(&hash, (uint32_t)state.order_mode);
        hash_u32(&hash, (uint32_t)state.camera_x_fp);
        hash_u32(&hash, (uint32_t)state.camera_y_fp);
        hash_u32(&hash, (uint32_t)state.focus_x_fp);
        hash_u32(&hash, (uint32_t)state.focus_y_fp);
        assert((state.focus_x_fp % (32 * 65536)) == 0);
        assert((state.focus_y_fp % (32 * 65536)) == 0);
    }
    return hash;
}

int main(void)
{
    const uint64_t first = run_fixed_seed_replay();
    const uint64_t second = run_fixed_seed_replay();
    assert(first == second);
    assert(first == UINT64_C(0x1E3935B548EA1784));
    printf("RTS_INPUT_REPLAY_SEED=12345 TICKS=512 HASH=%016llX\n",
           (unsigned long long)first);
    return 0;
}
