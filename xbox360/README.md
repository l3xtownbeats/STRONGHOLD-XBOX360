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


## Proposed V7 console-first RTS control design

This is the design target for the full gameplay layer; it does not claim that all callbacks are already wired into the current renderer/XEX. The design combines the proven cursor-selection and radial-menu approach of Halo Wars with the direct squad, stop/order and camera controls documented for Sudden Strike 4. References: Halo Wars 2 official control manual and contemporary control breakdowns; Sudden Strike 4 Xbox controller manual.

### Default battlefield controls

| Input | V7 action |
| --- | --- |
| Left stick | Move the world cursor/focus. Acceleration is gentle near center and reaches full speed smoothly; cursor snaps softly to nearby units/buildings. |
| Right stick | Pan the camera. Hold R3 to recenter camera on the current focus/selection. |
| A tap | Select one unit/building; confirm a menu choice; place the selected building at the cursor. |
| A hold + move LS | Paint/select multiple units; release A to commit selection. |
| B tap | Cancel current order/placement or close the topmost panel. Never resets the game. |
| X tap | Context action: move / work / interact / repair, depending on selection and target. |
| X hold | Open the contextual build/action radial; move LS to highlight, release X or press A to confirm. B closes without spending resources. |
| Y | Attack-move with selected troops; in a building context opens its primary special/action. |
| LB tap / RB tap | Previous / next saved control group. |
| LB hold | Select all currently owned combat units (hold threshold 250 ms). |
| RB hold | Select visible/nearby units of the current type (hold threshold 250 ms). |
| D-pad directions | Quick-select control groups 1–4; while a group is selected, hold a direction for 250 ms to assign the current selection to that group. |
| LT / RT | Smooth zoom out / zoom in (analog pressure, with a conservative speed cap). |
| LT + right stick | Fine camera pan; trigger modifier is explicit and never also zooms during the same frame. |
| Start | Pause menu. |
| Back/View | Objectives, mission map and alerts panel; B closes it. |
| Guide | Xbox system UI only; gameplay input is neutralized while the shell owns focus. |

### Comfort and accessibility rules

- No double-tap gesture performs a destructive or global reset. Reset/restart lives only in the pause menu and requires an explicit confirmation.
- No face button changes an invisible global BUILD/SQUAD mode. Actions are inferred from the current selection and target; the radial menu exposes available actions visibly.
- Tap and hold actions have a visible progress/hold hint and a 250 ms default threshold, adjustable in settings. Button edges are buffered for 2 simulation frames.
- Left-stick cursor deadzone starts at 8%; right-stick pan at 12%. Both use a smooth response curve, normalized diagonals, and independent sensitivity settings. Optional stick inversion and left-handed preset are supported.
- Soft target snapping is distance-limited and never steals the cursor while the player is moving it quickly. A clear highlight and target name appear before confirmation.
- Building placement shows footprint, orientation, affordability and collision validity before A commits. Invalid placement never consumes resources.
- Orders are visible and reversible: X issues work/move, Y attack-move, B cancels the pending order. Hold RT while issuing an order to queue it rather than replace the current order.
- A single contextual help strip displays only the three most relevant actions for the current selection. The complete layout is available in Pause → Controls.
- All functions must be usable without keyboard/mouse. Menus support stick and D-pad, with A confirm and B back consistently.

### Why this replaces the provisional V6 mapping

V6 currently uses Y to toggle BUILD/SQUAD, X for a building template, RT for next building/attack intent, and a double-B reset gesture. Those are awkward because they require remembering hidden modes and overload buttons with unrelated actions. V7 removes the hidden mode toggle and double-B reset, makes X the contextual action/build radial, gives Y the clear attack-move role, makes A the universal select/confirm button, and reserves triggers for continuous zoom/modifier use. LB/RB group selection follows established console RTS conventions; hold actions provide army-wide selection without sacrificing quick group cycling.

### Implementation gates (must pass before calling V7 complete)

1. Unit/building cursor hit-testing and soft snapping use actual world objects, not screen placeholders.
2. A-hold selection rectangle selects the correct units and respects ownership/visibility.
3. X contextual orders and Y attack-move dispatch to the original game simulation; no UI-only success stubs.
4. Build radial enumerates real Stronghold build categories/items, checks resources/prerequisites, and commits placement to the original economy/world systems.
5. Control groups persist for the mission session and recall the correct unit handles.
6. Analog zoom/pan, deadzones, diagonal normalization, focus loss and trigger modifiers pass deterministic host tests.
7. Complete Mission 1 is playable with controller only; verify on Xenia and then a physical RGH/JTAG console. A passing input unit test alone is not gameplay acceptance.

V7 is the recommended target layout, not a claim that the current executable already implements these game actions. Preserve all existing validated assets and unrelated subsystems while integrating it.
