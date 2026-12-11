/*
 * K5: isolated SDL-xenon audio qualification title.
 *
 * This title proves that SDL's native XSDK audio driver can queue PCM frames
 * through the Xbox 360 kernel audio API. It is not the Stronghold game audio
 * implementation and is deliberately excluded from STRONGHOLD_SOURCES.
 */
#include <SDL3/SDL.h>

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "xsdk/audio.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"

enum {
    K5_SAMPLE_RATE = 48000,
    K5_CHANNELS = 2,
    /* Queue four seconds, inspect halfway through while real audio remains queued. */
    K5_TONE_SECONDS = 4,
    K5_SAMPLE_AFTER_MS = 2000
};

static float k5_tone[(size_t)K5_SAMPLE_RATE * K5_TONE_SECONDS * K5_CHANNELS];

static void k5_fill_tone(void)
{
    const float tau = 6.2831853071795864769f;
    const uint32_t frames = (uint32_t)(sizeof(k5_tone) / (K5_CHANNELS * sizeof(k5_tone[0])));
    for (uint32_t frame = 0u; frame < frames; ++frame) {
        const float phase = tau * 440.0f * (float)frame / (float)K5_SAMPLE_RATE;
        const float sample = sinf(phase) * 0.18f;
        k5_tone[frame * K5_CHANNELS] = sample;
        k5_tone[frame * K5_CHANNELS + 1u] = sample;
    }
}

int main(void)
{
    if (!NT_SUCCESS(xsdk_log_open())) {
        return 1;
    }

    bool sdl_initialized = false;
    bool passed = false;
    SDL_AudioStream *stream = NULL;
    XsdkAudioStats stats = {0};

    xsdk_log_write("K5_AUDIO_PROBE_BEGIN SDL=3.4.10 backend=xSDK tone=440Hz");

    if (!SDL_SetHint(SDL_HINT_AUDIO_XSDK_HARDWARE_THREAD, "5")) {
        xsdk_log_write("K5_AUDIO_PROBE_WARN hint=%s error=%s",
            SDL_HINT_AUDIO_XSDK_HARDWARE_THREAD, SDL_GetError());
    }

    if (!SDL_Init(SDL_INIT_AUDIO)) {
        xsdk_log_write("K5_AUDIO_PROBE_FAIL operation=SDL_Init error=%s", SDL_GetError());
        goto cleanup;
    }
    sdl_initialized = true;

    const SDL_AudioSpec wanted = {
        .format = SDL_AUDIO_F32,
        .channels = K5_CHANNELS,
        .freq = K5_SAMPLE_RATE
    };
    stream = SDL_OpenAudioDeviceStream(
        SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &wanted, NULL, NULL);
    if (stream == NULL) {
        xsdk_log_write("K5_AUDIO_PROBE_FAIL operation=SDL_OpenAudioDeviceStream error=%s",
            SDL_GetError());
        goto cleanup;
    }

    k5_fill_tone();
    if (!SDL_PutAudioStreamData(stream, k5_tone, (int)sizeof(k5_tone))) {
        xsdk_log_write("K5_AUDIO_PROBE_FAIL operation=SDL_PutAudioStreamData error=%s",
            SDL_GetError());
        goto cleanup;
    }
    if (!SDL_ResumeAudioStreamDevice(stream)) {
        xsdk_log_write("K5_AUDIO_PROBE_FAIL operation=SDL_ResumeAudioStreamDevice error=%s",
            SDL_GetError());
        goto cleanup;
    }

    /* Do not wait past the queued tone: that would deliberately create a
     * post-playback empty stream and misclassify expected silence as underrun. */
    SDL_Delay(K5_SAMPLE_AFTER_MS);
    xsdk_audio_stats(&stats);
    const int queued_bytes = SDL_GetAudioStreamAvailable(stream);

    xsdk_log_write(
        "K5_AUDIO_STATS played=%u silent=%u fewest_queued=%u longest_wait_us=%u queued_bytes=%d",
        (unsigned)stats.played, (unsigned)stats.silent,
        (unsigned)stats.fewest_queued, (unsigned)stats.longest_wait_us,
        queued_bytes);

    /* Require actual kernel playback, no silent feeder frames, and audio
     * still queued at the sampling point. The latter proves we sampled during
     * active playback rather than after the tone naturally completed. */
    passed = stats.played > 0u && stats.silent == 0u && queued_bytes > 0;
    if (!passed) {
        xsdk_log_write("K5_AUDIO_PROBE_FAIL reason=%s",
            stats.played == 0u ? "no_kernel_frames_played" : "audio_feeder_underrun");
    }

cleanup:
    if (stream != NULL) {
        SDL_DestroyAudioStream(stream);
        stream = NULL;
    }
    if (sdl_initialized) {
        SDL_Quit();
    }
    xsdk_log_write("K5_AUDIO_PROBE_RESULT=%s", passed ? "PASS" : "FAIL");
    xsdk_log_close();
    return passed ? 0 : 2;
}
