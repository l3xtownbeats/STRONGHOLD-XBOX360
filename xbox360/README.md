# Stronghold — Xbox 360 native port

Target: Xbox 360 Xenon / RGH / JTAG / Freeboot. Native unsigned XEX2.

## Current native milestone

The current XEX is a hardware bring-up and original-asset rendering milestone, not yet the complete playable Stronghold game. It now:

- builds as a PowerPC Xenon XEX2 with xenosworks/xsdk;
- initializes Xenos GPU presentation at 720p and polls the Xbox 360 controller through XAM;
- supports Back to return to Aurora/dashboard;
- draws original TGX artwork from the Stronghold data directory through a native Xenos textured quad;
- validates the little-endian stronghold.mlb and sh.tex containers, including UTF-16LE text and Cyrillic previews;
- uses a bounds-checked TGX RLE decoder for literal, repeat, transparent and palette-indexed runs;
- decodes GM1 interface/font/animation sprites and packed 30×16 isometric land diamonds from `gm/tile_land8.gm1`, with RGB555 and palette-bank support;
- decodes the first MAP PKWARE-DCL section into its 256-colour indexed preview, using a bounded in-memory version of Mark Adler's blast decoder;
- renders a Cyrillic status overlay through XSDK's text renderer.

The startup-image search order is:

1. data/gfx/logo1.tgx
2. data/gfx/startup screen.tgx
3. data/gfx/frontend_main.tgx

The first existing, valid image is decoded and uploaded to a tiled Xenos texture. Transparency is currently composited over a dark background; the first renderer pass intentionally uses a single textured quad and avoids depending on a blend-state port.

## Installation on RGH/JTAG/Freeboot

Press Y to toggle the GM1 isometric tile demo when `data/gm/tile_land8.gm1` is available. Press X to show the first decodable MAP preview. Move the left stick to pan the terrain viewport; hold RT to pan faster. Press Back to return to Aurora. Use the XEX folder format for this development build. GOD is not needed: this is an unsigned homebrew XEX and Freeboot/JTAG launches it directly. The internal XDK target remains named `StrongholdXbox360`, but the post-build deployment image is `StrongholdHD.xex` (XEX2). The user-facing JTAG/Aurora folder contains exactly this one game executable; neither the internal target filename nor `StrongholdHD.xex` is shipped.

Create this folder on the console:

    Hdd1:\Games\Stronghold360\
      StrongholdHD.xex
      data\
        stronghold.mlb
        sh.tex
        gm\
        gfx\
        gfx8\
        fx\
        maps\
        help\
        binks\

Copy the contents of the InstallShield installer's App_Executables directory into data. Do not leave an extra App_Executables folder level between StrongholdHD.xex and the data files. The checker requires stronghold.mlb, sh.tex, and the six core directories gm, gfx, gfx8, fx, maps, and help. The binks folder is reported separately; FMV playback is not ported yet.

In Aurora, add Hdd1:\Games\Stronghold360\StrongholdHD.xex as a manual path or launch it from the file manager. A GOD container would add no benefit at this stage and would complicate rebuilding/debugging the unsigned title.

## Build acceleration

The GitHub Actions workflow:

- pins the exact xsdk revision used by the port;
- caches the compiled Xenon GCC/binutils/newlib cross-toolchain;
- uses the runner's parallel CPU count;
- builds only libxsdk.a and the host shader compiler libxsc.so, rather than the SDK's full probe suite;
- uses the system GLSL compiler for the two small TGX shaders;
- builds the title in Release mode and uploads the `StrongholdHD.xex` deployment image, the internal XDK linker output for build diagnostics, and the ELF.

The first clean build must compile the cross-toolchain. Later builds on the same branch restore it from cache and skip that expensive step.

## Remaining port work

This does not yet execute the original campaign or reproduce all game systems.

The controller-side build-preview slice (`rts_build_preview.c`) provides Russian validation hints and a deterministic 300 ms stable-target confirmation gate. It accepts a validation result from a future verified gameplay/map host; it does not invent water, slope, occupancy or enemy-zone semantics and does not place buildings. It is host-tested but is not yet wired to an original Stronghold gameplay loop. Its frame output can be serialized with a deterministic diagnostic formatter; platform logging remains a caller responsibility. The Sourcehold project is a useful parser/UI reference, but its upstream game loop is incomplete and its renderer relies on SDL_Renderer; SDL-xenon does not supply an Xbox video/GPU renderer.

Next engineering stages:

1. Validate the MLB/TEX parser against the actual extracted data directory on the console.
2. Compare the TGX decoder with several real files and correct any format edge cases found.
3. Decode GM1 tile-building overlay TGX pieces, collection offsets and atlases; then add sprite batching and proper alpha blending.
4. Port the remaining MAP sections, map terrain/height/object parsing and the scrolling/isometric map renderer.
5. Port menu, input/event, building/unit simulation and campaign state systems.
6. Replace OpenAL with XSDK audio. Keep Bink/FFmpeg videos disabled until gameplay is stable.
7. Test on a physical RGH/JTAG console and tune memory, frame pacing and asset upload budgets.

A successful CI XEX build proves packaging and cross-compilation, not that the title is already playable. Physical-console testing is still required.


### Build-time optimization

The native title and XSDK library use C only. The CI toolchain therefore builds binutils, the Xenon GCC C stage and newlib, and skips the unused GCC C++/libstdc++ frontend. The compiler cache is saved immediately after verification so later SDK/XEX builds restore it rather than rebuilding the cross-toolchain.


## Aurora deployment package

Every successful Xbox 360 CI build now also produces `Stronghold360_Aurora_XEX2.zip`. It contains a folder named `Stronghold360_Aurora`, exactly one user-facing game executable named `StrongholdHD.xex`, Russian installation notes, and a `data/` placeholder explaining where the user's original Stronghold data files must go. The package deliberately does not bundle proprietary game assets. A `SHA256SUMS.txt` file accompanies the ZIP and its single game XEX.


## Xbox 360 gamepad controls (current renderer milestone)

The current XEX uses an edge-triggered, controller-first layout:

| Control | Action |
| --- | --- |
| Left stick | Pan the isometric GM1 terrain view; shaped response curve and 7,849-unit dead zone reduce drift |\n| D-pad | Digital low-speed camera nudges; diagonal movement is normalized |
| LT | Gradually reduce camera pan speed for precision movement |
| RT | Gradually increase camera pan speed, up to 3x baseline |
| A | Recenter the terrain viewport |
| Y | Toggle the GM1 terrain demonstration |
| X | Toggle the first decoded MAP preview |
| B | Return to startup artwork |
| Back | Exit to Aurora/dashboard |

Trigger pressure is analog, and fractional pixel movement is accumulated between frames so small stick deflections do not get rounded away. Camera bounds are clamped safely even when an image is smaller than the display. These bindings operate the current diagnostic renderer only; they are not yet the final Stronghold gameplay scheme. The full RTS layer will use the left stick for camera movement, the right stick for on-screen pointer movement, A for select/confirm, B for cancel/context-back, X/Y for contextual commands, bumpers for cycling panels/units, and triggers for zoom or modifiers once those game systems exist.

## Fast original-asset staging

To avoid rebuilding or manually converting assets that the native runtime can
already read, stage the extracted original `App_Executables` tree byte-for-byte:

```sh
python3 tools/prepare_xbox360_assets.py /path/to/App_Executables ./Stronghold360/data
```

The script preserves every relative path and original byte, verifies SHA-256
after each copy, skips files already identical, and writes
`Stronghold360/ASSET_MANIFEST.json`. The manifest deliberately distinguishes
MAP preview parsing, MLB/TEX diagnostic probing, GM1/TGX host-bake inputs,
Bink video-adapter work, and formats still requiring review. These labels
describe the verified current code paths; they do not imply complete gameplay
support. Nothing is silently converted or discarded. This is asset staging,
not a claim that every copied format is already supported by the runtime.
The staging regression tests run before the expensive Xenon toolchain build in CI.
