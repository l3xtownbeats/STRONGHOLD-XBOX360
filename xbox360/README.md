# Stronghold — Xbox 360 port scaffold

Target: Xbox 360 RGH/JTAG/Freeboot, native XEX2.

## Current milestone

`StrongholdXbox360.xex` is a hardware bring-up probe, not a playable port. It is intended to establish the build and runtime path before engine integration:

- native XEX2 packaging with xenosworks/xsdk;
- direct Xenos display/present path at 720p;
- XAM gamepad polling;
- Back exits to the dashboard;
- left-stick axes and right trigger change the framebuffer clear colour.

The probe contains no Stronghold game assets or PC executable.

## Build

The GitHub Actions workflow `.github/workflows/build-xbox360.yml` builds the xsdk toolchain, xsdk library, and this target. It uploads the XEX as an Actions artifact.

For a local Linux/WSL build, follow the xsdk Getting Started guide, then:

```sh
cmake -S xbox360 -B build-xbox360 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk.cmake" \
  -DXSDK_TOOLCHAIN="$HOME/xsdk-gcc" \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build-xbox360
```

## Next port stages

1. Replace the PC SDL2 renderer with a small Xenos renderer (textures, alpha blend, render targets, lines, quads and atlas blits).
2. Adapt Sourcehold's input/event layer to XAM input and a gamepad cursor/action model.
3. Replace OpenAL with xsdk audio; retain the existing WAV/RAW asset decoders where feasible.
4. Port Bink/FFmpeg playback or establish a separately tested FMV fallback.
5. Link the Sourcehold game logic/parsers and validate progressively against the supplied Stronghold data directory.
6. Verify Russian text/font assets in-game and patch only the resources proven necessary.

A successful CI XEX build does not by itself prove runtime correctness on a physical console. The console test remains required.
