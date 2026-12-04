# RTS input-to-selection bridge — REV.93 slice

## Scope

`rts_input_router.c/.h` is a bounded, allocation-free coordinator between the existing XInput state tracker, timed pad command recognizer, unit selection model and four control groups. It makes those modules callable through one per-frame API without pretending that the original Stronghold world simulation is already present.

## Per-frame order

1. `stronghold_gamepad_update` calculates held/pressed/released edges and updates fixed-point cursor/camera positions.
2. `stronghold_pad_commands_update` recognizes A confirm/double-tap, D-pad squad tap/hold and the held-Y radial choice.
3. Double-tap A applies same-type selection only when a valid focused unit and bounded roster are supplied. Existing selection logic filters dead units and foreign owners.
4. D-pad short tap selects one of four groups; long hold assigns the current selection. The pad command recognizer reports one-based slot IDs; this bridge validates and converts them to the zero-based control-group API.
5. Confirm and radial menu intents remain output data for a future game-state adapter. The bridge does not invent action semantics for the original engine.

## Failure policy

Invalid selection storage, unavailable focus, invalid roster, absent control-group storage and failed selection/group mutations are reported explicitly. An input event is consumed once even when its associated operation fails; it is not replayed on subsequent frames. Existing selection/group functions perform their own bounds checks and mutation validation.

## Verification

`xbox360/tests/test_rts_input_router.c` covers friendly same-type selection, excluding dead/foreign units, hold-to-assign, tap-to-select, and fail-closed behavior when focus or group storage is unavailable. Fast Track compiles the bridge with `-std=c17 -Wall -Wextra -Werror -fanalyzer` against the production module sources.

## Acceptance boundary

This is a real integration seam among existing input/selection modules, but it is not yet called by `main.c`'s diagnostic preview loop and it is not connected to an original Stronghold simulation. A world-state adapter must supply the actual focused unit, unit roster, ownership, tile positions and command execution path before this can become the interactive game controller. Mouse-equivalent cursor targeting, rectangle selection gesture, attack/move/build commands and controller-driven frontend navigation remain open.
