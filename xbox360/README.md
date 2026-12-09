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

Press Y to toggle the GM1 isometric tile demo when `data/gm/tile_land8.gm1` is available. Press X to show the first decodable MAP preview. Move the left stick to pan the terrain viewport; hold RT to pan faster. Press Back to return to Aurora. Use the XEX folder format for this development build. GOD is not needed: this is an unsigned homebrew XEX and Freeboot/JTAG launches it directly. The build emits exactly one executable: StrongholdHD.xex.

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

Copy the contents of the InstallShield installer's App_Executables directory into data. Do not leave an extra App_Executables folder level beside StrongholdHD.xex and the data files. The checker requires stronghold.mlb, sh.tex, and the six core directories gm, gfx, gfx8, fx, maps, and help. The binks folder is reported separately; FMV playback is not ported yet.

In Aurora, add Hdd1:\Games\Stronghold360\default.xex as a manual path or launch it from the file manager. A GOD container would add no benefit at this stage and would complicate rebuilding/debugging the unsigned title.

## Build acceleration

The GitHub Actions workflow:

- pins the exact xsdk revision used by the port;
- caches the compiled Xenon GCC/binutils/newlib cross-toolchain;
- uses the runner's parallel CPU count;
- builds only libxsdk.a and the host shader compiler libxsc.so, rather than the SDK's full probe suite;
- uses the system GLSL compiler for the two small TGX shaders;
- builds the title in Release mode and uploads StrongholdHD.xex and the ELF.

The first clean build must compile the cross-toolchain. Later builds on the same branch restore it from cache and skip that expensive step.

## Remaining port work

This does not yet execute the original campaign or reproduce all game systems. The Sourcehold project is a useful parser/UI reference, but its upstream game loop is incomplete and its renderer relies on SDL_Renderer; SDL-xenon does not supply an Xbox video/GPU renderer.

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

Every successful Xbox 360 CI build now also produces `Stronghold360_Aurora_XEX2.zip`. It contains a folder named `Stronghold360_Aurora`, only `StrongholdHD.xex`, Russian installation notes, and a `data/` placeholder explaining where the user's original Stronghold data files must go. The package deliberately does not bundle proprietary game assets. A `SHA256SUMS.txt` file accompanies the ZIP and the XEX2 executable.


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


## Recommended console-first mouse-parity gamepad scheme — V8

The design goal is native-feeling Stronghold on Xbox 360, not a complicated RTS command system. The mapping preserves the two PC mouse buttons and makes the gamepad pointer behave like the Stronghold PC cursor.

| Control | V8 action |
|---|---|
| Left stick | Virtual mouse pointer; when pushed into the edge band it scrolls the map while staying at the edge |
| Right stick | Independent direct camera pan |
| A tap / hold | Left mouse click / drag-selection; selected troops move/attack by clicking the contextual destination/enemy |
| X tap / hold | Right mouse click (clear active build cursor / finish patrol route) / hold the original Stronghold camera tool menu |
| Y | Stop selected moving units |
| B | Cancel / close topmost panel |
| LT / RT | Smooth zoom out / zoom in |
| LB / RB | Previous / next control group |
| D-pad | Recall groups 1–4; hold a direction to assign the current selection |
| R3 | Center camera on cursor/current selection |
| Back / View | Objectives and map overview |
| Start | Pause |
| Guide | Xbox system UI only; neutralize gameplay input |

The official Stronghold HD manual makes the edge-scroll and held-right-button camera menu especially important: the pointer scrolls the map at the screen boundary, the minimap jumps to a chosen location, and holding the right mouse button opens rotate / zoom / flatten / hide-panel camera tools. It also confirms that selected units move or attack by left-clicking the destination/enemy; right-click clears the active build cursor and finishes advanced patrol routes. V8 deliberately maps these PC behaviors to LS edge-scroll, A/X mouse buttons, and the X-hold camera menu. The right stick is a convenient direct-pan alternative for crossing large maps quickly.

Comfort requirements: independent cursor/camera sensitivity; 8% LS and 12% RS radial deadzones; smooth acceleration; normalized diagonals; a soft 1/16 edge-scroll band; optional stick swap and Y inversion; gentle target snapping only at low cursor speed; no hidden BUILD/SQUAD toggle; no double-tap reset; visible invalid-placement feedback; complete operation without keyboard/mouse.

Acceptance gates:
1. Validate pointer movement, edge-scroll ramp and camera limits on all four edges.
2. Verify A mouse-left and X mouse-right in the PE guest, including hold/release and focus loss.
3. Verify X-hold camera wheel, all four camera functions and no accidental unit orders.
4. Verify LT/RT continuous zoom, R3 recenter and mini-map jump.
5. Verify real unit selection, move/work/attack, build placement, control groups and order feedback against the Stronghold simulation.
6. Complete Mission 1 using only the controller; test on Xenia and physical RGH/JTAG.

The current native XEX is not yet a complete playable game. The C input core implements soft left-stick pointer edge-scrolling with regression tests, and the Win32 HLE adapter now maps A/X to real guest left/right mouse buttons (holding X holds the guest's native right-button camera gesture). The original guest's camera wheel, continuous trigger zoom, minimap interaction, actual selection/build/order callbacks and complete controller-only mission still require execution and gameplay validation. Keep verified MAP/GM1/TGX assets and unrelated subsystems unchanged.
