# Bounded world runtime v1

**Status:** host-tested composition layer; not yet connected to the diagnostic `main.c` loop or a verified original MAP-to-world adapter.

## Purpose

`xbox360/world_runtime.c/.h` provides one bounded, caller-owned owner for the live unit roster, selection set, four control groups and the REV.93 controller router. It removes the need for callers to construct parallel array views and hand-wire the router every frame.

The module is C17, allocation-free and single-thread-owned. All backing arrays are supplied by the caller at initialization. No heap allocation, file I/O, global state, guessed MAP semantics or Crusader-derived movement rules are introduced.

## Runtime state

The unit roster uses structure-of-arrays storage compatible with `StrongholdUnitRoster`:

- stable unit ID;
- tile X/Y coordinates;
- type ID;
- owner ID;
- alive flag.

The runtime also owns a bounded selection buffer, fixed four-slot control-group storage and the normalized input router state. Unit IDs are unique for the lifetime of a runtime instance. Removed units are marked dead rather than compacting the roster, so indices for remaining units remain stable. Removed IDs cannot be re-added to the same runtime instance.

## API behavior

- `stronghold_world_runtime_init`: validates caller storage and initializes selection/group/router state.
- `stronghold_world_add_unit`: appends a live unit; rejects duplicate IDs and capacity overflow.
- `stronghold_world_remove_unit`: marks the unit dead, removes it from the current selection and clears focus if needed. Old group references are retained but are filtered against the current live roster when selected.
- `stronghold_world_set_unit_tile`: updates the logical tile coordinate of a live unit.
- `stronghold_world_set_focus`: accepts only a live unit owned by the local player.
- `stronghold_world_select_rectangle`: selects live local units in an inclusive tile rectangle.
- `stronghold_world_input_update`: creates a read-only roster view and routes one normalized controller sample through the existing input router. Double-tap type selection and D-pad group operations now operate on this same world-owned roster/selection/group state.
- `stronghold_world_get_unit`: returns a bounded read-only unit snapshot.

All mutations validate the runtime before changing state. Failed operations return explicit status and do not invent fallback units or commands.

## Verification

`xbox360/tests/test_world_runtime.c` covers:

1. roster initialization, insertion, duplicate rejection and capacity limits;
2. local-owner focus validation;
3. rectangle selection and tile-coordinate updates;
4. controller double-tap type selection against the live world roster;
5. removal cleanup for focus and selection;
6. dead-unit lookup and post-mutation invariant validation.

Fast Track compiles and runs the integration test with `-Wall -Wextra -Werror -fanalyzer`, then repeats it in the dedicated static-analysis pass. The native CMake/XEX2 target also compiles `world_runtime.c`.

## Explicit boundaries

This module is a first canonical **unit-state composition layer**, not the complete Stronghold world model. It does not yet contain buildings, map layers, terrain passability, construction placement, combat, economy ticking, campaign objectives, mission scripting, save/load or deterministic simulation time. It does not map MAP section values to GM1 records. Those fields must be added only after the original Stronghold 1 MAP/GM1 semantic gate has source-backed evidence.

The controller router still emits confirm/radial intents without assigning movement, attack or build semantics. The module is not called by `main.c`; therefore the diagnostic XEX does not yet expose these world-state actions in a playable session.

## Next integration boundary

1. Close the Stronghold 1 MAP/GM1 correspondence gate with source-locked MAP/GM1 data and cross-map evidence.
2. Add a verified map-to-world adapter that initializes terrain and object entities without reinterpreting unknown section values.
3. Add deterministic simulation ticks and explicit unit command queues.
4. Connect the input intents to verified move/attack/build command handlers.
5. Define versioned world serialization only after the complete state schema and compatibility rules are stable.
