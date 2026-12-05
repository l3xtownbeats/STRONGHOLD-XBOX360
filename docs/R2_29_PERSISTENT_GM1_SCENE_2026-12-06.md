# R2.29 — Persistent transactional GM1 scene ownership (2026-12-06)

## Change

Added map_gm1_scene_store.h/.c, linked it into the production XEX source list, and wired the MAP-1002 runtime binder to retain its validated scene-record array after the bind pass. Previously the code validated GM1 bindings and generated scene records, then immediately freed the scene.

The store owns at most 80,400 StrongholdMapGm1ScenePart records. It exposes a borrowed immutable view with count and revision; the pointer remains valid until a successful replacement or clear. The single-thread title main loop is the owner.

## Transaction semantics

A replacement allocates a candidate, builds every scene record through the existing MAP-lattice validator, and only then swaps the candidate into the store. Invalid/duplicate/descending tile indices, mismatched tile anchors, capacity overflow, allocation failure or revision exhaustion preserve the prior scene. Empty scenes are valid. Clear releases the array and invalidates the view.

The MAP binder preflights its command count, constructs the GM1-bound placed parts, persists the complete validated scene, logs the retained count/revision and releases only the temporary placements/bindings. The persistent store is explicitly cleared on normal shutdown and the presentation-open failure path.

## Tests

New test_map_gm1_scene_store.c checks initial no-view state, successful ownership, content readback, duplicate indices and mismatched anchors failing without damaging the prior scene, replacement/revision, empty scene, capacity rejection and repeated clear. It runs in asset-stage and Fast Track; Fast Track also runs GCC -fanalyzer.

## Acceptance boundary

Validated scene records are now retained for a later CPU/Xenos render pass. This commit does not rasterize GM1 source rectangles, bind type-3 atlas UVs or type-5 overlays to real Xenos draws, infer world-pixel camera projection, or implement original gameplay. No playable-game claim is made.
