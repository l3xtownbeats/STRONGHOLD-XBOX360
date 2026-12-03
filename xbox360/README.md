# Stronghold — Xbox 360 port scaffold

Target: Xbox 360 RGH/JTAG/Freeboot, native XEX2.

## Current milestone

StrongholdXbox360.xex is a hardware bring-up and data-layout probe, not a playable port. It checks:

- native XEX2 packaging with xenosworks/xsdk (title ID 0x53545250);
- Xenos display/present at 720p;
- XAM gamepad polling; Back exits to the dashboard;
- left-stick axes and right trigger change the framebuffer background;
- XSDK's built-in text rendering, including a Cyrillic glyph sample;
- the presence of the expected Stronghold data directory and core files.

The probe does not yet load or render Stronghold assets, execute the original campaign, or reproduce the original game.

## Data layout on the console

Put the XEX and the extracted data folder side by side. Example:

    Hdd1:\Games\Stronghold360\
      StrongholdXbox360.xex
      data\
        stronghold.mlb
        sh.tex
        gm\
        gfx\
        gfx8\
        fx\
        maps\
        help\
        binks\       (optional for the first boot; FMV playback is not ported)

Copy the contents of the installer's App_Executables directory into data; do not put another App_Executables level between the XEX and these files. The initial checker requires stronghold.mlb, sh.tex, and the six core directories gm, gfx, gfx8, fx, maps, and help. The binks folder is reported separately because FMV playback is deferred.

The probe reports the detected files/folders in its log and on screen. It does not parse the files yet.

## Build

The GitHub Actions workflow .github/workflows/build-xbox360.yml builds the xsdk toolchain, xsdk library, and this target. It uploads the XEX as an Actions artifact.

For a local Linux/WSL build, follow the xsdk Getting Started guide, then:

    cmake -S xbox360 -B build-xbox360 -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk.cmake" \
      -DXSDK_TOOLCHAIN="$HOME/xsdk-gcc" \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo
    cmake --build build-xbox360

## Next port stages

1. Validate stronghold.mlb and sh.tex with a minimal native parser and extract a few strings.
2. Upload and render a single TGX image through the Xenos texture path.
3. Implement GM1 atlas/tile rendering and MAP decompression.
4. Replace Sourcehold's PC SDL_Renderer dependency with a native Xenos renderer; SDL-xenon currently supplies input/audio/thread portability but no video/render/GPU driver.
5. Adapt gamepad control to the Stronghold menu and simulation input model.
6. Replace OpenAL with xsdk audio; defer Bink/FFmpeg playback until the core game works.
7. Port the missing menu, campaign and simulation systems; then verify all game modes and localization on a physical RGH/JTAG console.

A successful CI XEX build does not by itself prove runtime correctness on a physical console. The console test remains required.
