# Controller implementation journal — 2026-12-12

## V9 — approved muscle-memory controller integration

Branch: integration/ultimate-gamepad-control

### Design decisions

- Prioritize ordinary mouse parity over a large set of hidden combos: LS is virtual cursor + soft edge-scroll; RS is independent direct camera.
- A is guest LMB; X is guest RMB. RMB short-click retains the original cancel/finish-route behavior; holding X gives the original camera tool menu.
- LT + A is native Shift + LMB for additive/subtractive unit selection and drag-selection. LT zoom-out is suppressed while A or D-pad is active, avoiding accidental zoom while using the modifier.
- LT/RT otherwise remain analog wheel zoom-out/zoom-in.
- D-pad taps immediately recall groups 1–4; LT + D-pad assigns the current selection. The old 18-frame long-press assignment was removed.
- LB/RB use the active panel context: saved groups in battle (1–10), building categories in BUILD/TEMPLATE, menu tabs in menu contexts.
- L3 temporarily slows cursor movement; R3 recenters camera on the cursor; Start sends P/pause; B sends Escape/cancel.
- The original game manual's group hotkeys are 0–9, so player-facing groups are numbered 1–10 and group 10 maps to guest key 0.

### Code changes

- Added gamepad_config.h/.c: default profile, 14-button logical remapping, conflict-free swap semantics, per-stick deadzones and sensitivity, precision cursor factor, axis inversion, fixed 32-byte versioned profile with FNV-1a checksum.
- Added gamepad_config_store.h/.c: title-data load/save at game:/GameData/config/gamepad.bin, using the existing Nt*-backed platform file layer.
- Main frame loop now loads the profile, applies digital remapping once, applies per-stick tuning and inversion, and uses L3 for precision mode.
- Added L3 XAM physical-button translation.
- Added configurable update API in gamepad_state.c/.h, keeping legacy callers on safe 8%/12% defaults.
- Expanded STRONGHOLD_CONTROL_GROUP_COUNT from 4 to 10 and updated group hotkey translation for group 10 → original key 0.
- Removed D-pad long-press group assignment; tap recall is immediate and LT + tap assigns.
- Added context-aware LB/RB routing and explicit context setter.
- Added LT + A → Shift + LMB mapping to original USER32 guest input.
- Added a per-controller click recognizer: a second A press within 30 input frames and 8 screen pixels emits the original WM_LBUTTONDBLCLK; Shift-click never enters the double-click path.
- Added USER32 double-click injection and adapter regressions; release/reset clears the click recognizer.
- Fast Track now includes config sources/tests and recompiles the controller profile test.

### Tests changed/added

- test_gamepad_config.c: defaults, conflict-free remapping, sample conversion, sensitivity, profile encode/decode/checksum, alias-safe in-place conversion.
- test_gamepad_state.c: configured deadzones and vertical inversion.
- test_pad_commands.c: 10-group cycling, instant D-pad recall, LT + D-pad assignment, contextual building categories and menu tabs.
- test_control_groups.c: all ten group slots.
- test_gamepad_win32_adapter.c: group 10 → key 0, LT + A → Shift selection.

### Verification — Fast Track #6097

- Run: https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48862012828
- Head commit: `94979a0f58ef7ff9eec509efc26de2386f798130`.
- Result: **SUCCESS**.
- Passed: fast regression preflight, complete host test suite, host static analysis, R101, pinned XSDK compiler/libraries/toolchain preparation, native `StrongholdHD.xex` XEX2 build, XEX2 retail inspection, Xenia 14-second process-survival smoke, and experimental startup-slice Xenon compile.
- XEX2 inspection: `StrongholdHD.xex`, Title ID `0x53545250`, 2 libraries, 3 sections, 905,216 bytes.
- Experimental startup-slice XEX: 946,176 bytes; SHA-256 `8e45b8ccf2dc78c55da1d9b48f38154d0c364f4560a3ffae8385b1e7f51ab737`.
- Xenia smoke is deliberately a process-survival check: the process was alive at 14 seconds and then intentionally terminated by the 15-second timeout (exit 137). It does not prove guest WinMain, a valid original-game frame, or playable gameplay. The scan reports 33 Xenia-skipped PPC instructions, so behavior through affected functions remains unreliable.
- Fast Track uploads no public game artifact in this PR run; this is CI evidence, not a new game release.

### Additional corrections found by the regression suite

- Updated `test_unit_selection.c` storage sizing after the group count increased to ten.
- Widened `StrongholdControlGroups.assigned_mask` from 8 to 16 bits. The former mask silently truncated group slots 9 and 10; host tests now verify all ten slots.
- Removed duplicate test-only adapter state declarations; every adapter test now owns and initializes exactly one state object.

### Verification boundary / remaining work
- The config profile is loaded in the main loop, and save API is implemented. A visible in-game Controls editor that calls rebind/save is not yet attached to the original game's menu renderer.
- Double-click A now synthesizes WM_LBUTTONDBLCLK for same-type visible selection and is covered by the adapter host regression.
- Y creates a typed STOP action but has no verified guest-side click/key callback to the original Stop button yet.
- Back → map overview and live BUILD/SQUAD panel-context detection still need original-game host callbacks.
- PE guest startup/WinMain/game loop remain unclosed, so no complete gameplay, Xenia mission or physical FreeBoot/RGH acceptance is claimed.
- No source game assets, maps, missions, PE, localization, or renderer code were changed.

---

# Stronghold gamepad controller journal

## 2026-12-05 — Native controller V6

Branch: `integration/gamepad-native-v6`
PR: [#36 — Native gamepad control V6](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/pull/36)
Latest journal source revision: `d3d399996ceefc18449dfca56903c9a4b6f258ef`

### Implemented

- Corrected the existing C17 input axis ownership: LS controls camera; RS controls focus.
- Added radial 12% deadzone + cubic response to camera and radial 8% deadzone + linear response to focus.
- Added a two-input-frame edge buffer.
- Replaced double-A type pick, Y hold radial menu and D-pad hold group assignment with explicit IDLE/BUILD/SQUAD/TEMPLATE/MENU/PAUSE/SETTINGS routing.
- Added category selection, template preview, four squad group stepping, abstract troop-type selection, attack, patrol/hold, zoom tap and LT+LS-Y fine zoom requests.
- Added camera boost request from LB/RB outside SQUAD.
- Added deterministic rejection of ambiguous D-pad diagonals and simultaneous LB+RB group change.
- Added an explicit pre-camera axis ownership query so LT precision zoom and camera pan do not consume LS-Y simultaneously.
- B double-tap reset remains gated by clean B-only input and fixed-frame timing.
- Updated Fast Track path filters so edits to the existing controller sources and tests trigger repository CI.

### Verification

- Local controller slice: strict C17 Release 2/2.
- Local controller slice: ASan/UBSan 2/2.
- Remote Fast Track run `47444625336`: SMOKE FIRST PASS.
- The two controller host executables both passed in GATE-A:
  - `PASS: left-camera/right-focus, radial deadzones and 2-frame edge buffer`
  - `PASS: contextual Stronghold pad routing, menu, squads, zoom, template and cancel`
- The full GATE-A host job later failed at `tools/tests/test_public_asset_exclusion.py`, which flags existing `ARHIVE/Stronghold HD*.rar` audit archives. This same failure is present on base `main` commit `3b5e0d5243aa1e34af8f9196c2b583ddf82ab8f6` in run `47442847081`. The controller PR does not touch `ARHIVE/`, `ARHIVE_LOCK.json`, or CODEOWNERS.
- Pinned XSDK build was skipped by the fail-fast GATE-A job. No XEX2 build verification for V6, no Xenia gameplay integration, and no physical Freeboot acceptance are claimed.

### Integration boundaries

- `main.c` remains an incremental diagnostic MAP/asset renderer, not a playable RTS game loop.
- V6 emits controller context/action requests. It does not invent Stronghold building IDs, build costs, placement transactions, pathfinding semantics, or troop-order callbacks.
- The host/gameplay loop still needs to connect category/template outputs to the original building catalogue and placement/economy transaction, and squad outputs to the original unit roster/path/order systems.
- The host must apply the 1.3x camera multiplier from `camera_boost` and consume `zoom_axis_q1000` from the fine-zoom request.
- No NAND, flash, XeKeys or firmware operations are performed.

### K4 Xenos controller diagnostic integration

- Integrated SDL3 pad sampling into the existing `xbox360/k4_frame.c`; it now reads face buttons, Back/Start/Guide, D-pad, stick clicks, LB/RB, both stick axes and LT/RT.
- K4 samples are normalized into `StrongholdGamepadSample` and passed through the shared native C17 input state + context router. The overlay displays the current context, category, group, zoom preset, camera/focus coordinates and camera boost request.
- K4 writes action/state records through XSDK logging and the existing Nt* file log. The diagnostic deliberately states that squad actions are input-only because no real RTS unit host is attached.
- `StrongholdK4` now compiles `k4_frame.c`, `gamepad_state.c`, `pad_commands.c` and `camera.c`.
- Added SDL3/XSDK test-only fake declarations and `tools/tests/test_k4_controller_syntax.sh`. Fast Track runs this strict C17 syntax check with `-Wall -Wextra -Werror` before the broader host suite.
- Remote Fast Track run `47445429144` completed the **Fast regression checks** job step successfully after the K4 syntax check was added. The full host job was still in progress at journal update time; do not interpret the early syntax step as a full Gate-A or XEX2 pass.

- Remote Fast Track run `47445429144` confirmed `K4_CONTROLLER_SYNTAX_PASS: SDL3/XSDK host stubs + C17 -Wall -Wextra -Werror`, plus both controller executables passed. The broader host suite then stopped at the same pre-existing proprietary-archive exclusion gate. This proves host C syntax against test declarations only; the pinned SDL-xenon/XSDK binary build remains pending.
- The NT fake header guard was corrected after this run; the subsequent PR head triggers a fresh Fast Track run `47445577934` (queued at journal update time).
- K4 draws a white RS focus marker, prints the active Q16 zoom value and explicitly labels the world validator as not attached; no green/red placement validity is fabricated.

### Standalone K4 XEX build lane

- Added `k4-diagnostic` to Fast Track. It depends only on SMOKE, uses sparse checkout of README, `xbox360/` and required release validators, and never checks out `ARHIVE/` or private game payloads.
- The job independently runs source-level NAND/flash safety scans, restores/builds the pinned C-only XSDK toolchain and pinned SDL-xenon, then configures CMake with `STRONGHOLD_BUILD_K4=ON` and builds only target `StrongholdK4`.
- It validates `StrongholdK4.xex` through `inspect_xex2.py` and uploads it as a short-retention CI diagnostic artifact only. It does not create a GitHub Release, alter source archives or change the release-lock ledger.
- The XSDK and SDL cache keys use a K4-specific namespace to avoid concurrent cache-save races with the main GATE-A job.
- PR head at lane creation: `8391d19070bec8941870565d9827c5a9286d61ff`; Fast Track run `47446062422` was queued at journal update time. Do not claim a K4 XEX build until that job reports success and an artifact is present.

### V6 hardening — quick-cancel, LT transition and squad stance

- Corrected quick-cancel stick invalidation to match each stick's actual radial deadzone: LS 12% / RS 8%. A 9% RS movement now cancels a pending double-B sequence; added a regression.
- Added lt_suppressed_until_release. LT gestures are synchronized/suppressed when B/Back/Start/Y or a menu state consumes the frame. Holding LT into/out of Pause cannot create a delayed zoom or Patrol/Hold tap. Fine-zoom pre-query also refuses to take LS-Y while suppressed.
- Squad output now reports persistent patrol_mode and attack_mode. RT selects ATTACK, LT tap toggles PATROL/HOLD, and A can submit the selected stance through the native host. Leaving SQUAD or universal reset restores HOLD. K4 diagnostic overlay/log includes the stance.
- Added regression coverage for LT held through pause (release in pause and release after resume) and squad stance changes/exit.
- Workflow sparse-checkout manifest is kept exact: 9 workflow blocks now match 9 paths.yaml records. The K4-only job uses cone-compatible directories README.md, xbox360, tools/release; the policy test asserts this isolation and the XEX target/import inspection.
- Latest PR head at this journal entry: 117a08c9f19e273909fbca109332e2fa94893282; Fast Track run 47447299794 is pending. No result is claimed yet.

## V6 milestone update — K4 XEX and MAP focus inverse (2026-12-05)

### K4 native target — first PowerPC/XDK XEX build PASS

- Workflow run: `47446216313`.
- Source revision: `089265480dc0aa8ef4bf86b31bf1bbe2fa91664a` (earlier V6 branch revision; before latest LT/stance and map projection refinements).
- Pinned C-only XSDK compiler build, required XSDK libraries, and pinned SDL-xenon build all PASS.
- CMake built only `StrongholdK4.xex`; XEX2 inspector PASS:
  - Size: 2,322,432 bytes.
  - Title ID: `0x53545250`.
  - Libraries: 2.
  - Sections: 3.
- CI artifact: [Stronghold-K4-Diagnostic](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47446216313/artifacts/15901012660).
- Artifact ZIP SHA-256: `0975a633baac24c6c6e1876b7a8efafd9f4177624f4b0e5948cb3e610b155cbc`.
- This proves K4 PowerPC/XSDK + SDL-xenon compile and XEX2 structure only. It is not Xenia execution, physical Freeboot launch, or RTS gameplay acceptance.

### Inverse projection for real MAP focus

- Added `stronghold_map_unproject_pixel()` in `map_projection.h/.c`.
- Inverse projection is integer-only, uses 64-bit intermediates and deterministic nearest-tile rounding.
- Rejects points outside the existing 80,400-cell serialized diamond, using row bounds taken from `map_tiles.c`.
- Updated `test_map_projection_camera.c` to round-trip every one of 80,400 serialized MAP cells through project/unproject, plus invalid/outside/overflow cases.
- Fast Track compile command now links `map_tiles.c` and PR path filters include the map projection/test files.
- This proves coordinate geometry only. It does not assign MAP terrain semantics, define a GM1 lookup, or establish the runtime 32×32 world-unit conversion. The render origin and half-tile dimensions still require actual camera/render calibration.

### Current PR verification state

- Current PR #36 head: `532a91dc36c0ed4ad62b4caafd25337466e4458b`.
- PR is open, draft and mergeable.
- Fast Track run `47447888220` is pending/queued at this journal update; it must run the newest LT transition, stance, quick-cancel and 80,400-cell projection regressions.
- Earlier K4 run `47446216313` is PASS but predates these latest changes; a fresh K4 build is still required for the current head.

### Inverse projection edge-case tests and latest CI run

- The inverse projection API rejects aliased `tile_x`/`tile_y` output pointers.
- Added an exact half-cell test: a focus point halfway between cells rounds deterministically away from zero to the nearest MAP tile.
- Latest PR head: `688e534a7c5895359a4efb3470626853fb4a6a52`.
- Fast Track run `47448364929` has been queued for this head; no test result is claimed until its jobs finish.


## 2026-12-05 — Native Gameplay Bridge V1 (host adapter boundary)

- Added `native_gameplay_bridge.h/.c` and linked the adapter into the main C17 title target.
- The bridge routes camera/focus state and context-specific menu, build, squad, cancel, reset and mode intents only through callbacks supplied by a future original-game host.
- Confirm is routed exclusively by the active context (menu, build/template or squad); zoom-cycle/fine-zoom intents are acknowledged only by the camera callback.
- Missing host callbacks are reported as unsupported; callbacks that reject a transaction are reported as failed. Neither condition is reported as successful gameplay.
- Added strict host tests for action routing, context-exclusive confirm, zoom dispatch, missing callbacks and failed build transactions. Fast Track now compiles/runs this test and watches all three new source/test paths.
- **Integration limit:** this is a typed dispatch seam, not the original Stronghold runtime. No original executable entry points, building catalogue IDs, economy callbacks, unit handles, path/order functions, terrain lookup, or world-unit scale have been fabricated. The actual engine host still must be reverse-engineered/source-integrated and supply these callbacks.
- Current branch head at journal update: `7f26b4a8c4a4aa04f24966c9a4a953dabea7d5df`. CI was triggered for preceding commits; final test/XEX result for this exact head is pending. PR #36 remains draft and is four commits behind `main`; no mergeability or physical-console claim is made.


## 2026-12-05 — Bridge regression fix (V1 follow-up)

- Fast Track run `47461194431` exposed a real host-test regression in `test_routes_intents_without_fabricating_engine_calls`: the bridge's `MENU_ACTIONS` mask included generic `CONFIRM`, so a BUILD-context confirm was also delivered to the menu callback.
- Corrected `MENU_ACTIONS` to contain only explicit menu actions. Generic `CONFIRM` is now routed only by the active MENU/PAUSE/SETTINGS, BUILD/TEMPLATE, or SQUAD context branches.
- Fix commit: `0e6b2be9daf50c24f291e7c266bf7e76a0637d96`.
- The same strict regression test is retained; it verifies that BUILD confirmation does not leak to the menu callback while explicit OPEN_PAUSE remains independently routed.
- Validation run `47463429743` is in progress for this exact commit. No green result is claimed until Gate-A host tests and the K4 diagnostic build finish.

## 2026-12-06 — mandate axis alignment (partial V7)

- Changed the active V6 C17 controller to left-stick focus cursor and right-stick camera.
- Deadzones/responses now follow the mandate: LS 8% radial/linear; RS 12% radial/cubic.
- Fine zoom arbitration now consumes RS-Y rather than LS-Y; K4 and host tests updated.
- Regression tests verify independent stick ownership, deadzones and RS-Y zoom masking.
- Remaining non-compliant V6 mappings are explicitly open: LT/RT are still gesture actions, Back/Start are not yet pause/quick-command, LB/RB still request camera boost outside SQUAD, and the remap UI/native input callback are not implemented.# Controller implementation journal — 2026-12-12

## V9 — approved muscle-memory controller integration

Branch: integration/ultimate-gamepad-control

### Design decisions

- Prioritize ordinary mouse parity over a large set of hidden combos: LS is virtual cursor + soft edge-scroll; RS is independent direct camera.
- A is guest LMB; X is guest RMB. RMB short-click retains the original cancel/finish-route behavior; holding X gives the original camera tool menu.
- LT + A is native Shift + LMB for additive/subtractive unit selection and drag-selection. LT zoom-out is suppressed while A or D-pad is active, avoiding accidental zoom while using the modifier.
- LT/RT otherwise remain analog wheel zoom-out/zoom-in.
- D-pad taps immediately recall groups 1–4; LT + D-pad assigns the current selection. The old 18-frame long-press assignment was removed.
- LB/RB use the active panel context: saved groups in battle (1–10), building categories in BUILD/TEMPLATE, menu tabs in menu contexts.
- L3 temporarily slows cursor movement; R3 recenters camera on the cursor; Start sends P/pause; B sends Escape/cancel.
- The original game manual's group hotkeys are 0–9, so player-facing groups are numbered 1–10 and group 10 maps to guest key 0.

### Code changes

- Added gamepad_config.h/.c: default profile, 14-button logical remapping, conflict-free swap semantics, per-stick deadzones and sensitivity, precision cursor factor, axis inversion, fixed 32-byte versioned profile with FNV-1a checksum.
- Added gamepad_config_store.h/.c: title-data load/save at game:/GameData/config/gamepad.bin, using the existing Nt*-backed platform file layer.
- Main frame loop now loads the profile, applies digital remapping once, applies per-stick tuning and inversion, and uses L3 for precision mode.
- Added L3 XAM physical-button translation.
- Added configurable update API in gamepad_state.c/.h, keeping legacy callers on safe 8%/12% defaults.
- Expanded STRONGHOLD_CONTROL_GROUP_COUNT from 4 to 10 and updated group hotkey translation for group 10 → original key 0.
- Removed D-pad long-press group assignment; tap recall is immediate and LT + tap assigns.
- Added context-aware LB/RB routing and explicit context setter.
- Added LT + A → Shift + LMB mapping to original USER32 guest input.
- Added a per-controller click recognizer: a second A press within 30 input frames and 8 screen pixels emits the original WM_LBUTTONDBLCLK; Shift-click never enters the double-click path.
- Added USER32 double-click injection and adapter regressions; release/reset clears the click recognizer.
- Fast Track now includes config sources/tests and recompiles the controller profile test.

### Tests changed/added

- test_gamepad_config.c: defaults, conflict-free remapping, sample conversion, sensitivity, profile encode/decode/checksum, alias-safe in-place conversion.
- test_gamepad_state.c: configured deadzones and vertical inversion.
- test_pad_commands.c: 10-group cycling, instant D-pad recall, LT + D-pad assignment, contextual building categories and menu tabs.
- test_control_groups.c: all ten group slots.
- test_gamepad_win32_adapter.c: group 10 → key 0, LT + A → Shift selection.

### Verification — Fast Track #6097

- Run: https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/48862012828
- Head commit: `94979a0f58ef7ff9eec509efc26de2386f798130`.
- Result: **SUCCESS**.
- Passed: fast regression preflight, complete host test suite, host static analysis, R101, pinned XSDK compiler/libraries/toolchain preparation, native `StrongholdHD.xex` XEX2 build, XEX2 retail inspection, Xenia 14-second process-survival smoke, and experimental startup-slice Xenon compile.
- XEX2 inspection: `StrongholdHD.xex`, Title ID `0x53545250`, 2 libraries, 3 sections, 905,216 bytes.
- Experimental startup-slice XEX: 946,176 bytes; SHA-256 `8e45b8ccf2dc78c55da1d9b48f38154d0c364f4560a3ffae8385b1e7f51ab737`.
- Xenia smoke is deliberately a process-survival check: the process was alive at 14 seconds and then intentionally terminated by the 15-second timeout (exit 137). It does not prove guest WinMain, a valid original-game frame, or playable gameplay. The scan reports 33 Xenia-skipped PPC instructions, so behavior through affected functions remains unreliable.
- Fast Track uploads no public game artifact in this PR run; this is CI evidence, not a new game release.

### Additional corrections found by the regression suite

- Updated `test_unit_selection.c` storage sizing after the group count increased to ten.
- Widened `StrongholdControlGroups.assigned_mask` from 8 to 16 bits. The former mask silently truncated group slots 9 and 10; host tests now verify all ten slots.
- Removed duplicate test-only adapter state declarations; every adapter test now owns and initializes exactly one state object.

### Verification boundary / remaining work
- The config profile is loaded in the main loop, and save API is implemented. A visible in-game Controls editor that calls rebind/save is not yet attached to the original game's menu renderer.
- Double-click A now synthesizes WM_LBUTTONDBLCLK for same-type visible selection and is covered by the adapter host regression.
- Y creates a typed STOP action but has no verified guest-side click/key callback to the original Stop button yet.
- Back → map overview and live BUILD/SQUAD panel-context detection still need original-game host callbacks.
- PE guest startup/WinMain/game loop remain unclosed, so no complete gameplay, Xenia mission or physical FreeBoot/RGH acceptance is claimed.
- No source game assets, maps, missions, PE, localization, or renderer code were changed.

---

# Stronghold gamepad controller journal

## 2026-12-05 — Native controller V6

Branch: `integration/gamepad-native-v6`
PR: [#36 — Native gamepad control V6](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/pull/36)
Latest journal source revision: `d3d399996ceefc18449dfca56903c9a4b6f258ef`

### Implemented

- Corrected the existing C17 input axis ownership: LS controls camera; RS controls focus.
- Added radial 12% deadzone + cubic response to camera and radial 8% deadzone + linear response to focus.
- Added a two-input-frame edge buffer.
- Replaced double-A type pick, Y hold radial menu and D-pad hold group assignment with explicit IDLE/BUILD/SQUAD/TEMPLATE/MENU/PAUSE/SETTINGS routing.
- Added category selection, template preview, four squad group stepping, abstract troop-type selection, attack, patrol/hold, zoom tap and LT+LS-Y fine zoom requests.
- Added camera boost request from LB/RB outside SQUAD.
- Added deterministic rejection of ambiguous D-pad diagonals and simultaneous LB+RB group change.
- Added an explicit pre-camera axis ownership query so LT precision zoom and camera pan do not consume LS-Y simultaneously.
- B double-tap reset remains gated by clean B-only input and fixed-frame timing.
- Updated Fast Track path filters so edits to the existing controller sources and tests trigger repository CI.

### Verification

- Local controller slice: strict C17 Release 2/2.
- Local controller slice: ASan/UBSan 2/2.
- Remote Fast Track run `47444625336`: SMOKE FIRST PASS.
- The two controller host executables both passed in GATE-A:
  - `PASS: left-camera/right-focus, radial deadzones and 2-frame edge buffer`
  - `PASS: contextual Stronghold pad routing, menu, squads, zoom, template and cancel`
- The full GATE-A host job later failed at `tools/tests/test_public_asset_exclusion.py`, which flags existing `ARHIVE/Stronghold HD*.rar` audit archives. This same failure is present on base `main` commit `3b5e0d5243aa1e34af8f9196c2b583ddf82ab8f6` in run `47442847081`. The controller PR does not touch `ARHIVE/`, `ARHIVE_LOCK.json`, or CODEOWNERS.
- Pinned XSDK build was skipped by the fail-fast GATE-A job. No XEX2 build verification for V6, no Xenia gameplay integration, and no physical Freeboot acceptance are claimed.

### Integration boundaries

- `main.c` remains an incremental diagnostic MAP/asset renderer, not a playable RTS game loop.
- V6 emits controller context/action requests. It does not invent Stronghold building IDs, build costs, placement transactions, pathfinding semantics, or troop-order callbacks.
- The host/gameplay loop still needs to connect category/template outputs to the original building catalogue and placement/economy transaction, and squad outputs to the original unit roster/path/order systems.
- The host must apply the 1.3x camera multiplier from `camera_boost` and consume `zoom_axis_q1000` from the fine-zoom request.
- No NAND, flash, XeKeys or firmware operations are performed.

### K4 Xenos controller diagnostic integration

- Integrated SDL3 pad sampling into the existing `xbox360/k4_frame.c`; it now reads face buttons, Back/Start/Guide, D-pad, stick clicks, LB/RB, both stick axes and LT/RT.
- K4 samples are normalized into `StrongholdGamepadSample` and passed through the shared native C17 input state + context router. The overlay displays the current context, category, group, zoom preset, camera/focus coordinates and camera boost request.
- K4 writes action/state records through XSDK logging and the existing Nt* file log. The diagnostic deliberately states that squad actions are input-only because no real RTS unit host is attached.
- `StrongholdK4` now compiles `k4_frame.c`, `gamepad_state.c`, `pad_commands.c` and `camera.c`.
- Added SDL3/XSDK test-only fake declarations and `tools/tests/test_k4_controller_syntax.sh`. Fast Track runs this strict C17 syntax check with `-Wall -Wextra -Werror` before the broader host suite.
- Remote Fast Track run `47445429144` completed the **Fast regression checks** job step successfully after the K4 syntax check was added. The full host job was still in progress at journal update time; do not interpret the early syntax step as a full Gate-A or XEX2 pass.

- Remote Fast Track run `47445429144` confirmed `K4_CONTROLLER_SYNTAX_PASS: SDL3/XSDK host stubs + C17 -Wall -Wextra -Werror`, plus both controller executables passed. The broader host suite then stopped at the same pre-existing proprietary-archive exclusion gate. This proves host C syntax against test declarations only; the pinned SDL-xenon/XSDK binary build remains pending.
- The NT fake header guard was corrected after this run; the subsequent PR head triggers a fresh Fast Track run `47445577934` (queued at journal update time).
- K4 draws a white RS focus marker, prints the active Q16 zoom value and explicitly labels the world validator as not attached; no green/red placement validity is fabricated.

### Standalone K4 XEX build lane

- Added `k4-diagnostic` to Fast Track. It depends only on SMOKE, uses sparse checkout of README, `xbox360/` and required release validators, and never checks out `ARHIVE/` or private game payloads.
- The job independently runs source-level NAND/flash safety scans, restores/builds the pinned C-only XSDK toolchain and pinned SDL-xenon, then configures CMake with `STRONGHOLD_BUILD_K4=ON` and builds only target `StrongholdK4`.
- It validates `StrongholdK4.xex` through `inspect_xex2.py` and uploads it as a short-retention CI diagnostic artifact only. It does not create a GitHub Release, alter source archives or change the release-lock ledger.
- The XSDK and SDL cache keys use a K4-specific namespace to avoid concurrent cache-save races with the main GATE-A job.
- PR head at lane creation: `8391d19070bec8941870565d9827c5a9286d61ff`; Fast Track run `47446062422` was queued at journal update time. Do not claim a K4 XEX build until that job reports success and an artifact is present.

### V6 hardening — quick-cancel, LT transition and squad stance

- Corrected quick-cancel stick invalidation to match each stick's actual radial deadzone: LS 12% / RS 8%. A 9% RS movement now cancels a pending double-B sequence; added a regression.
- Added lt_suppressed_until_release. LT gestures are synchronized/suppressed when B/Back/Start/Y or a menu state consumes the frame. Holding LT into/out of Pause cannot create a delayed zoom or Patrol/Hold tap. Fine-zoom pre-query also refuses to take LS-Y while suppressed.
- Squad output now reports persistent patrol_mode and attack_mode. RT selects ATTACK, LT tap toggles PATROL/HOLD, and A can submit the selected stance through the native host. Leaving SQUAD or universal reset restores HOLD. K4 diagnostic overlay/log includes the stance.
- Added regression coverage for LT held through pause (release in pause and release after resume) and squad stance changes/exit.
- Workflow sparse-checkout manifest is kept exact: 9 workflow blocks now match 9 paths.yaml records. The K4-only job uses cone-compatible directories README.md, xbox360, tools/release; the policy test asserts this isolation and the XEX target/import inspection.
- Latest PR head at this journal entry: 117a08c9f19e273909fbca109332e2fa94893282; Fast Track run 47447299794 is pending. No result is claimed yet.

## V6 milestone update — K4 XEX and MAP focus inverse (2026-12-05)

### K4 native target — first PowerPC/XDK XEX build PASS

- Workflow run: `47446216313`.
- Source revision: `089265480dc0aa8ef4bf86b31bf1bbe2fa91664a` (earlier V6 branch revision; before latest LT/stance and map projection refinements).
- Pinned C-only XSDK compiler build, required XSDK libraries, and pinned SDL-xenon build all PASS.
- CMake built only `StrongholdK4.xex`; XEX2 inspector PASS:
  - Size: 2,322,432 bytes.
  - Title ID: `0x53545250`.
  - Libraries: 2.
  - Sections: 3.
- CI artifact: [Stronghold-K4-Diagnostic](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47446216313/artifacts/15901012660).
- Artifact ZIP SHA-256: `0975a633baac24c6c6e1876b7a8efafd9f4177624f4b0e5948cb3e610b155cbc`.
- This proves K4 PowerPC/XSDK + SDL-xenon compile and XEX2 structure only. It is not Xenia execution, physical Freeboot launch, or RTS gameplay acceptance.

### Inverse projection for real MAP focus

- Added `stronghold_map_unproject_pixel()` in `map_projection.h/.c`.
- Inverse projection is integer-only, uses 64-bit intermediates and deterministic nearest-tile rounding.
- Rejects points outside the existing 80,400-cell serialized diamond, using row bounds taken from `map_tiles.c`.
- Updated `test_map_projection_camera.c` to round-trip every one of 80,400 serialized MAP cells through project/unproject, plus invalid/outside/overflow cases.
- Fast Track compile command now links `map_tiles.c` and PR path filters include the map projection/test files.
- This proves coordinate geometry only. It does not assign MAP terrain semantics, define a GM1 lookup, or establish the runtime 32×32 world-unit conversion. The render origin and half-tile dimensions still require actual camera/render calibration.

### Current PR verification state

- Current PR #36 head: `532a91dc36c0ed4ad62b4caafd25337466e4458b`.
- PR is open, draft and mergeable.
- Fast Track run `47447888220` is pending/queued at this journal update; it must run the newest LT transition, stance, quick-cancel and 80,400-cell projection regressions.
- Earlier K4 run `47446216313` is PASS but predates these latest changes; a fresh K4 build is still required for the current head.

### Inverse projection edge-case tests and latest CI run

- The inverse projection API rejects aliased `tile_x`/`tile_y` output pointers.
- Added an exact half-cell test: a focus point halfway between cells rounds deterministically away from zero to the nearest MAP tile.
- Latest PR head: `688e534a7c5895359a4efb3470626853fb4a6a52`.
- Fast Track run `47448364929` has been queued for this head; no test result is claimed until its jobs finish.


## 2026-12-05 — Native Gameplay Bridge V1 (host adapter boundary)

- Added `native_gameplay_bridge.h/.c` and linked the adapter into the main C17 title target.
- The bridge routes camera/focus state and context-specific menu, build, squad, cancel, reset and mode intents only through callbacks supplied by a future original-game host.
- Confirm is routed exclusively by the active context (menu, build/template or squad); zoom-cycle/fine-zoom intents are acknowledged only by the camera callback.
- Missing host callbacks are reported as unsupported; callbacks that reject a transaction are reported as failed. Neither condition is reported as successful gameplay.
- Added strict host tests for action routing, context-exclusive confirm, zoom dispatch, missing callbacks and failed build transactions. Fast Track now compiles/runs this test and watches all three new source/test paths.
- **Integration limit:** this is a typed dispatch seam, not the original Stronghold runtime. No original executable entry points, building catalogue IDs, economy callbacks, unit handles, path/order functions, terrain lookup, or world-unit scale have been fabricated. The actual engine host still must be reverse-engineered/source-integrated and supply these callbacks.
- Current branch head at journal update: `7f26b4a8c4a4aa04f24966c9a4a953dabea7d5df`. CI was triggered for preceding commits; final test/XEX result for this exact head is pending. PR #36 remains draft and is four commits behind `main`; no mergeability or physical-console claim is made.


## 2026-12-05 — Bridge regression fix (V1 follow-up)

- Fast Track run `47461194431` exposed a real host-test regression in `test_routes_intents_without_fabricating_engine_calls`: the bridge's `MENU_ACTIONS` mask included generic `CONFIRM`, so a BUILD-context confirm was also delivered to the menu callback.
- Corrected `MENU_ACTIONS` to contain only explicit menu actions. Generic `CONFIRM` is now routed only by the active MENU/PAUSE/SETTINGS, BUILD/TEMPLATE, or SQUAD context branches.
- Fix commit: `0e6b2be9daf50c24f291e7c266bf7e76a0637d96`.
- The same strict regression test is retained; it verifies that BUILD confirmation does not leak to the menu callback while explicit OPEN_PAUSE remains independently routed.
- Validation run `47463429743` is in progress for this exact commit. No green result is claimed until Gate-A host tests and the K4 diagnostic build finish.

## 2026-12-06 — mandate axis alignment (partial V7)

- Changed the active V6 C17 controller to left-stick focus cursor and right-stick camera.
- Deadzones/responses now follow the mandate: LS 8% radial/linear; RS 12% radial/cubic.
- Fine zoom arbitration now consumes RS-Y rather than LS-Y; K4 and host tests updated.
- Regression tests verify independent stick ownership, deadzones and RS-Y zoom masking.
- Remaining non-compliant V6 mappings are explicitly open: LT/RT are still gesture actions, Back/Start are not yet pause/quick-command, LB/RB still request camera boost outside SQUAD, and the remap UI/native input callback are not implemented.

## 2026-12-12 — V9 native camera pan and Full Closure callback recovery

- Right-stick camera axes are now exported from the same configured radial-deadzone/cubic shaping path used by the camera model. In world/build/squad contexts, the USER32 adapter holds the original Stronghold HD arrow-key states; UI contexts continue to reserve arrows for D-pad focus navigation. The left-stick cursor coordinates remain independent.
- Main-loop vertical inversion was being applied twice: `stronghold_gamepad_config_apply()` already inverted the normalized sample, and `stronghold_gamepad_update_tuned()` received the same inversion flags again. The main loop now treats the profile-normalized sample as authoritative and disables the second inversion pass. The lower-level tuned API remains available for direct callers/tests.
- The 2026-12-11 Full Closure run `48862012804` successfully compiled and linked the zero-TODO Xenon closure but Xenia failed closed on the runtime-observed callback target `0x00551660` (unsupported dispatch, `0xE0000003`). The uploaded original-PE disassembly and CFG probe prove this is a recovered 10-byte function start: `B9 18 CF 29 01 E9 36 AE F0 FF`, an adjustor thunk that jumps to already-lifted `0x0045C4A0`. It is added as a byte-verified runtime seed; the closure gate is increased from 26 to 27 exact observed starts.
- These source/test changes await a fresh Fast Track and Full Closure rerun. No stable WinMain/gameplay, Xenia mission completion, or physical FreeBoot acceptance is claimed by this journal entry.
