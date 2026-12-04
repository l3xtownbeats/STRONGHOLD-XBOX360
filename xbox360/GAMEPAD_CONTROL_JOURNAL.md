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
