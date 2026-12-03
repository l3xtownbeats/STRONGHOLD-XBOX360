# Stronghold — Xbox 360 port scaffold

Target: Xbox 360 RGH/JTAG/Freeboot, native XEX2.

## Current milestone

StrongholdXbox360.xex is a native hardware and asset-validation probe, not a playable port. It checks:

- native XEX2 packaging with xenosworks/xsdk (title ID 0x53545250);
- Xenos display/present at 720p and XAM gamepad input;
- controller-driven framebuffer colour; Back exits to the dashboard;
- XSDK text rendering with a Cyrillic glyph sample;
- the Stronghold data folder and six expected asset subfolders;
- bounded parsing of the little-endian stronghold.mlb and sh.tex text containers, including UTF-16LE to UTF-8 previews;
- a standalone TGX RLE decoder for literal, repeated and transparent runs, including palette-bank mode and bounds checks.

The binary asset parsers explicitly decode little-endian values. This is required because the Xbox 360 Xenon CPU is PowerPC big-endian; the original PC parser reads file words directly into native integers and cannot be reused unchanged.

The TGX decoder is currently a tested CPU-side module; it is not yet connected to Xenos texture upload. The probe does not yet render GM1/MAP graphics, execute the original campaign, or reproduce the original game.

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
        binks\       (optional; FMV playback is not ported)

Copy the contents of the installer's App_Executables directory into data; do not put another App_Executables level between the XEX and these files. The checker requires stronghold.mlb, sh.tex, and the six core directories gm, gfx, gfx8, fx, maps, and help. The binks folder is reported separately because FMV playback is deferred.

## Build

The GitHub Actions workflow .github/workflows/build-xbox360.yml builds the xsdk toolchain, xsdk library, and this target. It uploads the XEX as an Actions artifact.

For a local Linux/WSL build, follow the xsdk Getting Started guide, then:

    cmake -S xbox360 -B build-xbox360 -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk.cmake" \
      -DXSDK_TOOLCHAIN="$HOME/xsdk-gcc" \
      -DCMAKE_BUILD_TYPE=RelWithDebInfo
    cmake --build build-xbox360

## Next port stages

1. Run the MLB/TEX checks on the actual extracted asset directory and correct any format assumptions from the resulting log.
2. Compare the TGX decoder against real extracted TGX files, then upload and render one decoded image through Xenos.
3. Implement GM1 atlas/tile rendering and MAP decompression.
4. Replace Sourcehold's PC SDL_Renderer dependency with a native Xenos renderer; SDL-xenon supplies input/audio/thread portability but no video/render/GPU driver.
5. Adapt gamepad control to the Stronghold menu and simulation input model.
6. Replace OpenAL with xsdk audio; defer Bink/FFmpeg playback until the core game works.
7. Port the missing menu, campaign and simulation systems; then verify the game on a physical RGH/JTAG console.

A successful CI XEX build does not prove runtime correctness on a physical console. The console test remains required.
