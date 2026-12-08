# Xbox 360 gamepad UX — Stronghold HD

Status: design baseline for the native port; this document does not claim that every action is already wired to the gameplay runtime.

## Design goals

- Full playability with one Xbox 360 controller; no keyboard or mouse required.
- One primary meaning per face button; avoid multi-button chords for frequent actions.
- Keep the pointer visible and predictable, with cursor snapping to selectable units/buildings and valid placement anchors.
- Separate pointer movement from camera movement.
- Context-sensitive radial menus with no more than eight visible choices per page.
- Every destructive/ambiguous action has a clear cancel path; menu transitions consume the current input frame.

## Reference analysis

### Console RTS references

The default interaction model should follow the strongest Xbox 360 RTS conventions from Halo Wars and Command & Conquer 3: Kane's Wrath:
- Halo Wars: left stick moves the crosshair, right stick controls camera, A selects, B cancels, X issues the primary order, Y invokes a special action; LB/RB provide broad unit-selection shortcuts; D-pad jumps between strategic locations. Its radial menu limits clutter and supports quick building/research.
- Command & Conquer 3: Kane's Wrath demonstrates holding a trigger to open a radial command/build menu and selecting a wedge with the stick.
- These references are interaction patterns, not code or assets to copy.

### The Neverhood Xbox 360 port reference

The public listing identifies The Neverhood (Port)[JTAG][RUS](Фаргус)(Karoless 2026) as a native PC-to-Xbox 360 point-and-click adventure port. Publicly indexed listing material does not expose a verified button-by-button controller map. Therefore, do not claim its exact bindings are known until the actual port package, README, screenshots, or gameplay capture is inspected.

The useful transferable idea is the point-and-click interaction model: an analog stick drives a persistent on-screen pointer, A performs a left-click/confirm, and B performs cancel/back (and, only where contextually safe, a secondary/right-click action). Stronghold must extend this with RTS camera, selection, orders, groups, and construction.

## Proposed default layout: Halo Wars-style

| Input | Stronghold action |
|---|---|
| Left stick | Move world pointer/cursor; soft acceleration and fine control near targets |
| Right stick | Pan camera; no rotation in the fixed/isometric view |
| A | Select unit/building; confirm menu choice; place currently selected building when placement is valid |
| B | Cancel current mode, close radial/menu, deselect; never silently reset the whole session |
| X | Context order: move, gather, attack, interact, or rally depending on selected target |
| Y | Contextual special action: stance, patrol/hold, demolish confirmation, or unit ability |
| RT (hold) | Contextual radial menu: build, recruit, research, unit orders; up to eight wedges per page |
| LT (hold) | Precision mode: slower cursor movement and additive “paint” selection while dragging across units |
| LB | Select all visible/local military units (context-aware) |
| RB | Select all owned units of the current type / cycle local selection group |
| D-pad | Strategic shortcuts: up base, left/right cycle groups or alerts, down next army/idle worker; exact destinations depend on available runtime data |
| L3 (click) | Recenter camera on current selection / home base when nothing is selected |
| R3 (hold) | Precision pointer mode: 25% cursor speed for accurate selection and building placement |
| RB (hold) | Camera fast-pan boost (1.6×); tap behavior remains context-dependent |
| Back | Objectives / campaign map |
| Start | Pause menu |
| Guide | System-reserved; never intercept |

## Interaction details

1. **Pointer and camera:** pointer coordinates are screen-space and remain stable while the camera pans. Camera movement must not move the pointer unexpectedly. Clamp the pointer to the viewport; use target snapping with hysteresis so the highlight does not flicker between nearby units.
2. **Selection:** tap A selects one target. Hold LT + move the left stick to paint-select multiple units; release LT to commit. A double-tap shortcut may select all units of the same type only if it does not conflict with normal confirmation.
3. **Orders:** after selecting units, X on terrain issues move; X on a resource issues gather; X on an enemy issues attack. The cursor preview must show the resulting order before dispatch when practical.
4. **Construction:** RT opens a radial menu. Select a category/building with a single stick direction plus A. Enter placement mode; move pointer, show green/red footprint, A commits, B cancels. No resource deduction until the native build transaction succeeds.
5. **Radial menu:** no more than eight visible entries; keep wedge positions stable within a menu family. Show icon, Russian label, resource cost, and disabled reason. RT release/press semantics must be consistent and tested for accidental activation.
6. **Feedback:** show contextual button hints in Russian, selected-unit count, current order, placement validity, and a short confirmation cue. Provide adjustable cursor speed, camera speed, deadzones, and invert-Y.
7. **Accessibility:** all essential actions must have a non-chord alternative; hold durations are configurable. Menu focus must wrap predictably and support D-pad navigation as a fallback.

## Implementation notes against current input code

Current `xbox360/main.c` calls `stronghold_gamepad_update_layout(..., STRONGHOLD_PAD_LAYOUT_HALO_WARS, ...)`: the active runtime mapping is LS = pointer and RS = camera. `STRONGHOLD_PAD_LAYOUT_CLASSIC` remains an alternate API layout. `pad_commands.c` contains context states, buffered button edges, B cancel handling, LT fine-zoom/axis consumption, category shortcuts, and build-template transitions. The active call currently passes `selected_units = 0`, and the repository does not yet attach the command output to a native RTS unit/building host; therefore selection, placement and orders remain integration work, not completed gameplay.

Next implementation should:
- Preserve the explicit layout API; keep Halo Wars-style LS-pointer/RS-camera as the active default, with the alternate layout available for testing.
- Keep mapping centralized in the input layer; gameplay systems must consume semantic actions, not raw pad buttons.
- Retain the hybrid linear/cubic response and R3 precision hold (25% pointer speed); verify behavior at multiple frame rates before tuning constants.
- L3 is a gameplay camera-recenter click. RB hold is the fast-pan modifier; R3 must never alter camera motion.
- LT currently owns fine zoom / zoom-axis consumption. Do not also assign LT paint-selection until a conflict-free gesture is designed and tested; use a dedicated drag-select state with explicit begin/update/commit/cancel semantics.
- Add unit tests for both layouts, cursor/camera independence, radial-menu edge semantics, hold/tap disambiguation, drag-selection state transitions, and cancellation in every context.
- Wire semantic actions to real selection, construction, movement, attack, and menu runtime handlers. The current zero selected-unit count and absence of an attached RTS command host are explicit blockers. Input-unit PASS is not proof of playable gameplay.

## Acceptance tests

- Complete a tutorial/economy mission using only a controller, from title screen through victory/defeat and save/load.
- Select a single unit, a mixed group, all local units, and all units of one type without accidental deselection.
- Build a structure from radial menu through valid placement and resource transaction; invalid placement must not spend resources.
- Issue move/gather/attack/patrol/hold orders and verify the actual simulation state changes.
- Navigate all menus and campaign screens; no keyboard/mouse prompts or inaccessible focus states.
- Verify cursor precision (normal and R3 25% mode), snapping, deadzones, L3 recenter, RB fast-pan, camera pan/zoom, and no input leakage during screen transitions on Xenia and physical Freeboot/RGH hardware.

## Research references

- Halo Wars controller layout and radial/selection behavior: https://www.halopedia.org/HW%3AControl_schemes
- Halo Wars design interview on the circle menu and D-pad map navigation: https://www.gamesradar.com/halo-wars-interview/
- Command & Conquer 3: Kane's Wrath radial interface: https://www.gamespot.com/articles/command-and-conquer-3-kanes-wrath-updated-hands-on-xbox-360-interface-and-controls/1100-6191472/
- The Neverhood JTAG/RUS port listing: https://xboxfan.ru/viewtopic.php?id=4489#p9597


## Implementation update — production default

The production input loop now selects `STRONGHOLD_PAD_LAYOUT_HALO_WARS`:
- left stick drives the screen-space pointer;
- right stick pans the camera;
- LT fine zoom consumes right-stick Y only, so pointer vertical movement remains available;
- the legacy left-stick-camera/right-stick-pointer layout remains available through `STRONGHOLD_PAD_LAYOUT_CLASSIC` for fallback and regression testing.

The mapping is implemented centrally in `gamepad_state.c`; gameplay command routing remains semantic and does not change raw button meanings. The host test covers both layouts, cursor/camera independence, and the zoom-axis ownership rule.

This is input-layer integration only. It does not claim that all game actions are already connected to a live Stronghold simulation. In particular, selection/order/build dispatch and on-screen radial rendering still require end-to-end runtime acceptance.
