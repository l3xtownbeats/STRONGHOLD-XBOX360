# Xbox 360 RTS controller and UI architecture for Stronghold HD

**Journal date:** 2026-12-09  
**Target:** Xbox 360 Xenon/Xenos, Freeboot/RGH/JTAG, Aurora  
**Status:** source audit and implementation contract; no claim of gameplay acceptance.

## 1. Design decision

Stronghold HD must behave like a first-party Xbox 360 strategy game, not like a PC game with a keyboard emulator bolted on. Keep the original simulation and content where they are reusable, but replace desktop-only interaction with a controller-first input/UI layer.

Use a hybrid of two proven Xbox 360 RTS patterns:

1. **Command & Conquer 3 / Battle for Middle-earth II:** left stick moves a visible virtual mouse cursor; right stick pans the camera; A selects; contextual radial/command menus expose build and unit actions; triggers and bumpers provide modifiers and groups.
2. **Halo Wars:** contextual circular menus, a bounded number of high-value choices, selection brush/paint, camera bookmarks, and generous target snapping. Its design was intentionally built around the controller instead of mechanically copying a PC interface.

Stronghold is an economy/building RTS, so its build catalogue should use a radial category → item flow, but retain a precise cursor for placement, map inspection, and legacy dialogs. Do not copy Halo Wars' game logic or assets; reuse only interaction patterns.

## 2. Research findings

### Xbox 360 games

- **Halo Wars:** Ensemble described the circle menu as the central interface for units, buildings and leader powers; the D-pad jumps between map locations/armies. The team reported spending the first 12–18 months concentrating on controls. Sources: GamesRadar interview and Shacknews E3 preview.
- **Command & Conquer 3: Tiberium Wars:** the Xbox 360 control scheme used the left stick as mouse cursor, right stick as camera, A to select, and trigger-held contextual menus navigated with the D-pad. Source: Ars Technica hands-on.
- **Kane's Wrath:** its CommandStick radial menu opened with RT and used the left stick to select a direction, then A to confirm. Source: VideoGamer review and GameSpot hands-on.
- **Civilization Revolution:** the right stick moves the cursor, while the left stick handles unit movement; this is a turn-based alternative, not the best direct match for Stronghold.
- **Tom Clancy's EndWar:** nested command menus and unit groups provide a useful reference for command grammar, but voice control is optional and not a baseline dependency.

### Open source / reusable engineering references

- **xenosworks/xsdk (MIT):** primary platform reference for native XEX, XAM, threads, files, audio, text and direct Xenos GPU programming. Read GETTING_STARTED, GUIDE, PITFALLS, PARITY and samples. Use its console-proven GPU synchronization, memory alignment and file-system rules as the platform contract.
- **Stu1dd3m0n9/xbox-360-port-enablers:** small RXDK-360 examples for D3D9 framebuffer, XAudio2, XInput, threading and timers. Use as a secondary implementation reference and verify each API against the pinned XSDK/toolchain used by this project.
- **frankischilling/libSDLx360:** historical Xbox 360 SDL-style adaptation using D3D9, XAudio2, controller input and console filesystem/threading. Useful for the abstraction boundary, not as a current production dependency without a full source/toolchain audit.
- **OpenRA (GPL-3.0-or-later):** strong reference for RTS command dispatch, contextual orders, selection, groups, UI and deterministic simulation separation. Its C#/SDL/OpenGL desktop runtime is not a drop-in Xenon dependency; do not copy code into this project unless the license and compatibility implications are deliberately accepted.
- **0 A.D. (GPL-2.0-or-later):** useful reference for separating input dispatch, GUI and simulation, plus AI/economy/campaign architecture. Its large C++ desktop engine and renderer are not a practical direct Xbox 360 port target.
- **XenFusion:** Xbox 360 engine reference for Direct3D 9, shaders, scene/UI and audio/video subsystem boundaries. Audit maturity, license and hardware evidence before adopting any component.
- **Wii2Xenon:** useful example of isolating controller semantics (button down/held/up, sticks, triggers, rumble) from platform input and mapping them to XInput/Xenos. Treat as a small experimental reference, not a production dependency.

Use public code as a source of algorithms and API patterns. Do not import another game's proprietary code, art, sound or data. Check each repository's current license and exact revision before any code reuse.

## 3. Existing Stronghold implementation audit

Current files on main (reviewed 2026-12-09):

- `xbox360/gamepad_state.c/.h`: normalized XAM sample, radial dead zones, left-stick virtual cursor, right-stick camera pan, button edges and a two-frame input buffer.
- `xbox360/pad_commands.c/.h`: contextual build/squad/menu/pause/settings state machine, category selection, templates, groups, zoom gestures and conflict rejection.
- `xbox360/gamepad_win32_adapter.c/.h`: translates controller state into guest USER32 key, mouse-button, cursor and wheel state.
- `xbox360/camera.c/.h`: fixed-point camera and zoom.
- `xbox360/rts_input.c/.h`: a second, older RTS input model.
- `xbox360/main.c`: polls the physical XAM sample, normalizes it once, updates V6 gamepad and pad-command state, then injects USER32 input only when the experimental guest runtime is active.
- `xbox360/tests/test_gamepad_state.c`, `test_pad_commands.c`, `test_gamepad_win32_adapter.c`: host regressions exist for the main controller modules.

### Findings that must be resolved before calling input production-ready

1. **Two incompatible stick contracts exist.** `gamepad_state.h` says left stick = cursor and right stick = camera. `rts_input.c` instead uses left stick = camera and right stick = focus cursor. The latter is not currently called by `main.c`, but both modules are compiled into the target. Keep one canonical mapping and mark the other module legacy or remove it after proving no call sites remain.
2. **Potential duplicate right-stick action.** `gamepad_state.c` pans the host camera with the right stick, while `gamepad_win32_adapter.c` also synthesizes VK_LEFT/UP/RIGHT/DOWN from the right stick in every UI context. If the guest consumes those arrow keys for camera/navigation while the host camera also consumes the same axis, movement can be doubled or leak into menus. Add explicit input ownership by context; one axis must have one owner per frame.
3. **The adapter receives resolved command context but currently does not use it to arbitrate arrow-key injection.** Menu navigation, guest camera movement and host preview camera movement must be distinct modes.
4. **Selection assistance is not yet a complete subsystem.** Add candidate hit-testing, sticky target selection, drag/paint selection and deterministic tie-breaking; do not snap to arbitrary screen pixels or select through occluding UI.
5. **Current command mapping is an incremental V6 scheme, not yet a complete final game UI.** The current build/template/squad state machine needs to be tied to real game transactions and the original Stronghold menu, placement and unit-order semantics. A UI action must never fabricate a successful build or order.

## 4. Canonical controller contract

The following is the proposed baseline. Keep it data-driven so remapping and accessibility options do not require changing simulation code.

| Control | Primary action | Contextual behavior |
|---|---|---|
| Left stick | Move virtual cursor | Radial-menu direction while a wheel is open |
| Right stick | Pan camera | Zoom/fine pan only while an explicit modifier owns the axis |
| A | Select / confirm | Hold A to paint-select eligible units; release commits selection |
| B | Cancel / back | First press cancels current modal action; never silently exits gameplay |
| X | Context action | Place/confirm a selected build or issue the highlighted order |
| Y | Open/close command layer | Toggle build/squad command mode only when no modal UI owns input |
| LT | Modifier | Select-all/selection modifier; hold+RS-Y may own fine zoom only if enabled |
| RT | Context wheel | Open radial menu; wheel selection must not also move cursor/camera |
| LB / RB | Group cycle | With a modifier, assign/reassign group; avoid ambiguous simultaneous chords |
| D-pad | Camera bookmarks / quick categories | In menus, navigate focus; in gameplay, jump to base, army, alerts or saved bookmarks |
| Start | Pause/settings | Modal pause layer |
| Back | Objectives/map overview | Must not alias pause and cancel in the same context |
| Guide | System-owned | Never intercept or synthesize Guide; neutralize guest input while XAM system UI is open |

The mapping is intentionally close to C&C3's cursor/camera split while adopting Halo Wars' contextual wheel and selection-assist patterns. Exact face-button actions must be validated against Stronghold's original command semantics before final lock.

## 5. UI architecture

Use five layers with strict input ownership:

1. **Platform sample:** read XAM/XInput once per frame; normalize signed axes, triggers, button masks, disconnect and Guide state.
2. **Input router:** produce pressed/held/released edges, radial dead-zone output, repeat timers, and one owner for each stick/trigger. No gameplay side effects.
3. **UI focus/cursor:** virtual cursor in display coordinates; safe-area clamp; menu focus; hit-test; snap candidates; drag/paint selection; cursor visibility and animation.
4. **Command model:** contextual build wheel, unit command wheel, groups, camera bookmarks, pause/settings. Emits semantic intents only.
5. **Simulation transaction:** validates affordability, build placement, path/order and selection; commits or rejects; returns explicit result to the UI.

The PC guest adapter is a separate compatibility backend. It may translate a semantic controller action into a real Win32 mouse/key event only when the guest runtime owns that UI. The native UI and guest adapter must never both process the same input frame.

### Radial menu rules

- Keep the first-level wheel to 6–8 options maximum.
- Use categories first (defence, food, military, support), then a second ring/list for actual structures.
- Hold RT to open; release RT to commit only when a valid sector is selected; B cancels.
- Add a dead zone at the center so neutral stick input never selects an option.
- Sector hysteresis prevents flicker near boundaries.
- Show cost, required materials, footprint and placement validity before commit.
- Disabled/unaffordable items remain visible but are clearly disabled; no silent substitution.
- Selection changes must not commit until A/release according to the final interaction convention.

### Cursor and selection rules

- Cursor movement uses fixed-step time scaling, radial dead zone and a configurable acceleration curve.
- Cursor coordinates are clamped to the active viewport after letterbox/safe-area transforms.
- Selection snapping uses a bounded radius and a stable score: screen distance, target priority, visibility/occlusion and current-selection continuity.
- When multiple candidates tie, use a stable entity ID tie-breaker to avoid frame-to-frame flicker.
- Holding A enters paint-select; each eligible unit can be added once; releasing A commits the selection.
- UI panels have hit-test priority over world objects. A click through a panel is forbidden.
- The cursor may magnetically follow a selected unit only while an explicit follow modifier is held; never permanently steal cursor control.

## 6. Xbox 360 hardware/runtime constraints

- Target Xenon PPC and Xenos directly; do not assume desktop Win32, DirectInput, DirectDraw, OpenGL, Vulkan or a desktop SDL backend exists on the console.
- Use XAM/XInput for the controller and XSDK/Xenos for rendering. Preserve Guide/system UI ownership and neutralize guest inputs when system dialogs are open.
- Respect Xenos GPU memory alignment, write-combined memory rules, cache invalidation, fences, command-processor pacing and whole-register constant writes. See the pinned XSDK PITFALLS/GUIDE documents.
- Use bounded allocations and stream the approximately 800 MB original corpus from storage; never attempt to preload the entire corpus into RAM.
- Use fixed-step simulation and frame-time-based cursor/camera movement. Clamp pathological frame deltas after stalls; do not let controller movement depend on variable render FPS.
- Profile on a physical console. Xenia is a fast smoke/regression environment but cannot certify Xenos presentation, controller timing, GPU memory behavior, audio latency or Freeboot launch behavior.

## 7. Implementation sequence

### C0 — Freeze and clean the controller contract
- Declare `gamepad_state.c` + `pad_commands.c` the only canonical controller state machine.
- Audit all call sites of `rts_input.c`; remove it from the production source list if unused, or adapt it to the canonical contract with tests.
- Add an input-owner enum per frame: cursor, camera, radial wheel, menu, zoom, system UI.
- Gate right-stick arrow injection in the Win32 adapter by the active owner/context; add regressions for no double dispatch and no menu leakage.
- Add disconnect, reconnect, Guide-open, focus-loss and neutralization tests.

### C1 — Cursor quality and target assistance
- Add deterministic cursor acceleration and fixed-step movement.
- Add a world-query interface for visible selectable entities and build-placement candidates.
- Implement sticky snapping, target priority, selection paint and drag-box selection.
- Add deterministic replay tests for boundary ties, occlusion, viewport resize and map edges.

### C2 — Console-native command UI
- Implement build and unit radial wheels with 6–8 sectors, two-level navigation and accessibility settings.
- Integrate actual building definitions, resource costs, footprint validation and build queue transactions.
- Integrate actual unit selection, groups, movement/attack/patrol/hold orders and feedback.
- Add camera bookmarks and alerts.

### C3 — Original game integration
- Preserve the original PC simulation through the PE32/PCRecomp route where compatible.
- Keep guest Win32 mouse/key translation only for original UI components not yet replaced.
- Replace desktop-only menu/window assumptions incrementally with native XAM/Xenos UI.
- Keep one authoritative simulation state; do not maintain a second independent game economy or unit model.

### C4 — Acceptance
- Host tests: all state transitions, stick ownership, cursor, selection, radial sectors, command transactions, disconnect and system UI.
- Differential PC reference tests: identical selection/build/order intent and correct map coordinates at fixed scenes.
- Xenia: boot, menus, cursor, camera, build wheel, placement and selection smoke tests with screenshots/logs.
- Physical Freeboot/RGH/JTAG: controller disconnect/reconnect, Guide open/close, 30-minute input stress, camera-edge behavior, menu focus, selection precision and full mission play.
- Report median/p95 frame time, cursor response latency, missed inputs, memory and crash count. No release claim from CI compile alone.

## 8. Acceptance gates

| Gate | Required evidence |
|---|---|
| Input ABI | XAM sample mapping and edge semantics pass host tests |
| Ownership | Exactly one subsystem consumes each axis/button per frame |
| Cursor | Stable 720p cursor, no jitter, correct safe-area and letterbox transforms |
| Selection | Unit/building selection, paint-select and no UI click-through |
| Commands | Real build/order transaction succeeds or returns a visible rejection |
| Menus | All menus navigable without keyboard/mouse; radial menu has no sector flicker |
| Stability | No stuck keys/buttons after disconnect, Guide or focus changes |
| Performance | Measured on physical console under representative busy scenes |
| Full game | Campaign mission, save/load, economy, AI, audio and long-session test pass |

## 9. Sources

- Halo Wars developer interview: https://www.gamesradar.com/halo-wars-interview/
- Halo Wars E3 controller design: https://www.shacknews.com/article/48055/e3-07-halo-wars-first
- Halo Wars control scheme: https://www.halopedia.org/HW:Control_schemes
- Command & Conquer 3 Xbox 360 controls: https://arstechnica.com/gaming/2007/04/demo-impressions-command-and-conquer-3-tiberium-wars-360/
- Kane's Wrath CommandStick radial menu: https://www.videogamer.com/reviews/20080625120629-command-and-conquer-3-kanes-wrath-review/
- Civilization Revolution controls: https://strategywiki.org/wiki/Civilization_Revolution/Controls
- XSDK: https://github.com/xenosworks/xsdk
- Xbox 360 port enablers: https://github.com/Stu1dd3m0n9/xbox-360-port-enablers
- SDLx360: https://github.com/frankischilling/libSDLx360
- OpenRA: https://github.com/OpenRA/OpenRA
- 0 A.D.: https://github.com/0ad/0ad
- XenFusion: https://github.com/parkerallan/XenFusion
- Wii2Xenon: https://github.com/EliasXbox/Wii2Xenon

