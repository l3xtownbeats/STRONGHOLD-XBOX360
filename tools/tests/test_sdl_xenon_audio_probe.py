#!/usr/bin/env python3
"""Guard the isolated SDL-xenon K5 qualification target and its CI pin."""
from pathlib import Path

cmake = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
workflow = Path(".github/workflows/fast-track.yml").read_text(encoding="utf-8")
source = Path("xbox360/k5_audio.c").read_text(encoding="utf-8")
audit = Path("xbox360/RENDER_INPUT_AUDIO_AUDIT.md").read_text(encoding="utf-8")
mss = Path("xbox360/win32_hle.c").read_text(encoding="utf-8")

SDL_XENON_REV = "adb87a744ae056f1849718770cf198fa6c4899f9"
assert f"SDL_XENON_REV: {SDL_XENON_REV}" in workflow
assert "https://github.com/xenosworks/SDL-xenon.git" in workflow
assert 'SDL_BUILD="$SDL_SOURCE/build-xsdk"' in workflow
assert 'git -C "$SDL_SOURCE" fetch --depth 1 origin "$SDL_XENON_REV"' in workflow
assert 'test "$(git -C "$SDL_SOURCE" rev-parse HEAD)" = "$SDL_XENON_REV"' in workflow
assert """grep -Fq '#define SDL_HINT_AUDIO_XSDK_HARDWARE_THREAD "SDL_AUDIO_XSDK_HARDWARE_THREAD"'""" in workflow
assert "grep -Fq 'set(SDL_AUDIO_DRIVER_XSDK 1)'" in workflow
assert "python3 tools/tests/test_sdl_xenon_audio_probe.py" in workflow
assert "K5_SDL_XENON_XEX2_BUILD_PASS" in workflow
assert "-DSDL_JOYSTICK=OFF -DSDL_HAPTIC=OFF" in workflow
assert "inspect_xex2.py" in workflow and "StrongholdK5.xex" in workflow

k5_block = cmake.split(
    'option(STRONGHOLD_BUILD_K5_AUDIO', 1
)[1]
assert "add_executable(StrongholdK5 k5_audio.c)" in k5_block
assert "target_link_libraries(StrongholdK5 PRIVATE SDL3::SDL3-static)" in k5_block
assert "xsdk_add_xex(" in k5_block and "Stronghold K5 SDL Audio Qualification" in k5_block
production_sources = cmake.split("set(STRONGHOLD_SOURCES", 1)[1].split("\n)", 1)[0]
assert "k5_audio.c" not in production_sources
assert "target_link_libraries(StrongholdHD PRIVATE SDL3::SDL3-static)" not in cmake

for marker in (
    "SDL_HINT_AUDIO_XSDK_HARDWARE_THREAD",
    "SDL_OpenAudioDeviceStream",
    "SDL_PutAudioStreamData",
    "SDL_ResumeAudioStreamDevice",
    "xsdk_audio_stats(&stats)",
    "K5_TONE_SECONDS = 4",
    "K5_SAMPLE_AFTER_MS = 2000",
    "stats.played > 0u && stats.silent == 0u && queued_bytes > 0",
):
    assert marker in source, f"K5 audio probe missing {marker}"

assert "K5_AUDIO_STATS" in source and "K5_AUDIO_PROBE_RESULT" in source
assert "K5_PLAYBACK_EXTRA_MS" not in source
assert "SDL-xenon qualification path" in audit
# Keep the real game on the explicit offline Miles path until sample/stream HLE is complete.
assert "finish_offline_network_stdcall(cpu, context, 16u, 1u);" in mss
assert "AIL_waveOutOpen" in audit and "does not replace" in audit
print(f"PASS: SDL-xenon {SDL_XENON_REV} is pinned and K5 stays isolated from the production StrongholdHD XEX")
