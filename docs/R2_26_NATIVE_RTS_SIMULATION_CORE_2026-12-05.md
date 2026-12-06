# R2.26 — Native RTS simulation transaction core (2026-12-05)

## Implemented

Added the missing `rts_input.h`, `rts_simulation.h`, and `rts_simulation.c` layers and linked both C modules plus the existing controller input source into the production XEX target.

The simulation core provides fixed-point focus conversion to the Sourcehold-verified 400×400 diamond MAP domain; blueprint lookup; callback-driven build-footprint checks for map bounds, water, occupancy, enemy-zone and slope; atomic inventory reservation/build-order enqueue; and an allocation-free group-order queue with player-owner/alive filtering and all-or-nothing batch insertion.

Controller X updates now select a deterministic template from the current category (tower/farm/barracks/workshop), while A carries the current movement/patrol/attack order mode to the simulation dispatcher.

## Regression tests

The formerly orphaned `test_rts_simulation.c` is now compiled by Fast Track in both strict host mode and GCC `-fanalyzer` mode. It exercises:
- valid build placement and resource reservation;
- rejection of water without mutating existing orders/reservations;
- atomic group commands under queue exhaustion;
- filtering of dead and foreign-owner units;
- every one of the 80,400 serialized MAP tile coordinates round-tripped to and from focus-space;
- controller category/template mapping and order-mode propagation.

The old assertion that expected an invalid placement to reduce ten previously reserved units to five contradicted transactional ledger semantics. It now checks that both prior successful orders and all ten reserved units remain intact.

## Acceptance boundary

This is a deterministic native RTS simulation layer, not a recovered implementation of the original PC Stronghold engine. Live host wiring still needs authenticated MAP cell facts, a version-verified blueprint/cost table, live unit roster and real engine/render updates. Unknown terrain facts fail closed. The original PE32 guest-execution path remains incomplete and is not silently replaced by this simulation.

## R2.26.1 hardening

A follow-up review changed unit-order queue validation from pairwise duplicate-sequence scanning to a linear strictly-increasing sequence check. The append guard now rejects an enqueue if advancing `next_sequence` would wrap `uint64_t`, including the single-order boundary case. Footprint rotation must match the blueprint rotation field, and slope validation compares the full minimum-to-maximum height range rather than each cell only against the first cell. A regression pins the `UINT64_MAX` single-order edge case.
