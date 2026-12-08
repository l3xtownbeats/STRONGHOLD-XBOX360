# Xbox 360 Controller Building Placement Design

Status: implementation specification; not a claim that the placement system is already integrated.
Date: 2026-12-09

## Design goals

- Preserve original Stronghold HD placement rules and simulation outcomes.
- Make the controller workflow feel as close as possible to precise mouse placement.
- Never commit a building because a button was held, repeated, or sampled twice.
- Keep placement preview, validation, and final commit driven by the original game's authoritative placement logic.
- Keep the left stick on the virtual cursor and the right stick on camera movement.
- Do not invent restrictions for individual buildings. Read their real footprint, terrain, rotation, access, cost, and prerequisite data from the game.

## Canonical input mapping

- Left stick: virtual cursor; cursor acceleration is low near centre and faster at full deflection.
- Right stick: camera pan; independent of cursor movement.
- A: confirm / place; for drag-build tools, press begins the stroke and release commits it.
- B: cancel current placement or close the current sub-menu; never places anything.
- X: contextual secondary action (inspect/select when no placement tool is active; use only if the original command context supports it).
- Y: open/close the command/build palette.
- LB/RB: cycle build categories or rotate only when the selected original building supports rotation.
- D-pad: discrete UI focus/navigation; never inject camera movement.
- Start: pause/menu. Guide is always owned by the Xbox system.

All actions are edge-triggered. Button repeat must never generate repeated placement commits.

## Interaction state machine

States:
1. NORMAL — no placement tool. Cursor selects existing objects/UI.
2. PALETTE — category/building selection. Cursor is constrained to UI focus.
3. PREVIEW_SINGLE — one building ghost follows the map cursor.
4. PREVIEW_STROKE — a line/area tool is active (walls/fences/other native drag tools).
5. COMMIT_PENDING — a valid one-shot placement was requested; wait for authoritative game result.
6. INVALID — preview remains visible with red footprint and a concise reason; commit is blocked.
7. CANCELLED — tool cleared, cursor returns to NORMAL.

Transitions:
- NORMAL + Y -> PALETTE.
- PALETTE + A on a building -> PREVIEW_SINGLE.
- PREVIEW_SINGLE + left-stick motion -> update ghost position and validation only.
- PREVIEW_SINGLE + A tap (press then release) -> one placement request. On success, preserve the same building ghost for rapid repeated placement, matching the original workflow. On failure, keep the ghost and show the actual failure reason.
- PREVIEW_SINGLE + B -> NORMAL.
- PREVIEW_SINGLE + LB/RB -> rotate only if the original object supports orientation changes; otherwise no-op with no hidden state change.
- PREVIEW_STROKE + A press -> capture start anchor.
- PREVIEW_STROKE + cursor movement while A held -> preview the full stroke; do not mutate the map or spend resources.
- PREVIEW_STROKE + A release -> validate the entire stroke atomically, then commit once. If any segment is invalid or unaffordable, reject the whole stroke and retain the preview for correction.
- Any placement state + B -> cancel without spending resources.
- Guide/system overlay, focus loss, controller disconnect, pause, or modal UI -> cancel active stroke, release all synthesized inputs, and prevent a stale commit on resume.

## Single-building placement (e.g. Woodcutter's Hut)

1. Select the building from its original category/build list.
2. Show a translucent ghost at the cursor with the complete footprint, not just its anchor tile.
3. Continuously run the original placement validator.
4. Green/valid means the current footprint can be placed now; red/invalid means placement is blocked.
5. Display cost and current available resources. If unaffordable, show an explicit resource warning and block A.
6. A tap commits exactly one building. The preview remains active after success so the player can place several huts quickly.
7. B exits placement. No long-press timeout should accidentally place a building.

Woodcutter's Hut-specific assistance:
- Show nearby tree density / expected usefulness as advisory information only, if the original simulation exposes that data.
- Prefer a small optional tree-coverage overlay while previewing; do not force placement beside trees unless the original game validator requires it.
- Do not promise worker pathing or tree access based on a controller-side approximation. The original path/access and job-assignment systems remain authoritative.
- After commit, preserve original worker assignment and resource behavior. Do not create a second Xbox-only woodcutter simulation.

## Drag placement (walls and any original drag-build tool)

- A press captures a world-space start anchor.
- While held, move the cursor to define the end point. Render the complete proposed segment and its cost.
- The player can move the right stick to pan the camera during the stroke without moving the captured world-space start anchor.
- A release is the only commit event.
- Validate every segment and total cost before changing the map. One invalid segment rejects the complete operation; no partial walls.
- Show length, total cost, and invalid segment locations before release.
- B cancels the stroke.
- On release, consume the input edge once; a held or duplicated frame cannot build twice.

## Placement feedback

- Valid preview: green footprint plus cost.
- Invalid terrain/occupied footprint: red affected cells, no commit.
- Insufficient resources: keep footprint geometry visible, add resource warning, no commit.
- Missing prerequisite: show the exact prerequisite from original game state.
- Blocked access: distinguish it from collision only if the original validator exposes that reason.
- Successful commit: short confirmation sound/haptic pulse if the Xbox runtime supports it; no blocking animation.
- Rejected commit: short distinct error cue; keep preview active.

Do not use colour alone: add an icon/text reason and a clear outline for accessibility.

## Cursor precision and camera behaviour

- Use fixed-point cursor coordinates and deterministic frame-time integration.
- Radial deadzone, stable acceleration curve, and a lower sensitivity tier when LT is held.
- Cursor must remain at the same world location when camera pans; update screen projection from world coordinates rather than reinterpreting the cursor as a new world point.
- Provide a fine-placement modifier (LT + left stick) with slow cursor speed. LT must not alter A press/release semantics.
- Clamp cursor to the playable viewport and never let it drift under a modal UI panel.
- Do not move the cursor when the right stick pans the camera.
- Use one authoritative cursor and one input owner per frame.

## Object-specific rules

- Generic buildings: use each object's actual footprint, orientation support, terrain constraints, prerequisites, and resource costs.
- Woodcutter's Hut: show optional tree-density guidance; retain original placement validator and job logic.
- Gatehouse / directional structures: expose orientation only when the original object supports it; preview must update footprint and access direction before commit.
- Walls / line tools: use drag-and-release transactional placement.
- Stockpile / Granary / Keep: preserve original special rules and campaign prerequisites. Do not bypass mission gates.
- Existing-building removal: a separate explicit Delete mode, never share the placement confirm action implicitly. Require a second confirmation for valuable/unique mission-critical structures if the original game rules permit deletion.

## Safety and failure invariants

- No resource deduction during preview.
- No partial commit for a multi-segment stroke.
- No duplicate commit from button repeat, frame jitter, reconnect, or input replay.
- No commit after B, pause, Guide, focus loss, or disconnect.
- Invalid placement never changes simulation state.
- The original game code decides final legality, resource cost, worker assignment, and construction result.
- Host-side UI may predict placement only for feedback; final commit always revalidates in the game thread at the commit frame.
- Placement requests are tagged with a monotonically increasing input sequence number and consumed once.

## Required tests before enabling the feature

1. A tap places exactly one building; a 2-second A hold places no more than one.
2. Releasing A outside the map/UI does not place.
3. B cancels without cost or mutation.
4. Invalid footprint and insufficient resources never mutate resources or map.
5. Moving cursor and camera independently preserves the intended world tile.
6. Camera pan during a wall stroke preserves its world-space start anchor.
7. Wall stroke with one invalid segment commits zero segments.
8. Controller disconnect, Guide, pause, and focus loss cannot leave A held or commit stale placement.
9. Reconnect starts neutral; no phantom button edge.
10. Woodcutter's Hut overlay is advisory and does not change original placement legality.
11. Campaign Keep/Granary prerequisites are enforced by the original game.
12. Stress test rapid repeated placements, long holds, frame stalls, and alternating valid/invalid tiles.

## Reference to original game behaviour

The Stronghold HD manual states that the player selects a building and left-clicks the map to place it; an inaccessible footprint is shown in red; right-click clears the building cursor. The same manual describes drag-and-release placement for walls and says the entire wall becomes invalid if any piece is invalid. The controller design preserves these semantics: A tap is the mouse click, B is right-click/cancel, and A press-drag-release is the wall stroke.

This document is a controller/UX specification. It does not claim the underlying PE32 placement code, game simulation, renderer, or Xbox 360 build already implements these behaviours.
