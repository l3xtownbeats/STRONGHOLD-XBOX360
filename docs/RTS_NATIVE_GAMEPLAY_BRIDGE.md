# Native gameplay bridge V1

**Status:** C17 adapter contract and host regression coverage added. Original Stronghold runtime callbacks are not yet bound; this module does not claim live in-game construction or unit movement.

## Purpose

rts_native_bridge is the hand-off boundary between the existing RTS simulation queues and version-verified functions in the original Stronghold runtime. It does not create a second simulation and does not infer engine memory layouts, resource IDs, building IDs or unit semantics.

The XSDK target compiles this module as C17. The adapter consumes the existing:

- StrongholdBuildOrderQueue and StrongholdInventory;
- StrongholdRtsUnitOrderQueue;
- MAP serialized tile indices and the existing RTS simulation types.

## Callback contract

Both callbacks are mandatory at bridge initialization.

A native callback returns exactly one of:

- RETRY — no game-engine mutation occurred; the queued work stays available for a later tick.
- REJECTED — no game-engine mutation occurred; the work is rejected. Build reservations are released; rejected unit commands are acknowledged and removed.
- ACCEPTED — the original engine transaction has committed. For a build, the adapter then commits the reserved resources in the port's inventory ledger. For a unit order, it acknowledges the command.

Build callbacks receive a stable copy of an active StrongholdBuildOrder and must be idempotent by order_id. They must perform the original game's placement/economy transaction as one logical commit, including rechecking native constraints at commit time. Unit callbacks must resolve the unit_id against the live game state, confirm the unit still exists and belongs to the player, then apply the order mode and serialized target tile.

Callbacks execute synchronously on the single game-logic thread. They must not re-enter or mutate the bridge queues. RETRY and REJECTED must never be returned after an engine-side mutation. ACCEPTED must only be returned after the engine-side transaction is committed.

## Queue behavior and failure handling

A build queue order becomes ACTIVE before it is passed to the native callback. RETRY preserves the ACTIVE order and its resource reservation. REJECTED cancels the order and releases the reservation. ACCEPTED completes the queue item and commits the ledger reservation.

If the engine reports ACCEPTED but the ledger cannot commit, or a queue acknowledgement fails after a callback, the bridge enters a terminal faulted state. All later dispatch attempts fail closed; the host must stop gameplay dispatch and reconcile the engine/ledger state rather than retry a possibly committed transaction.

Unit orders are peeked without removal. RETRY leaves the head unchanged. ACCEPTED and REJECTED remove exactly the acknowledged (unit_id, sequence) record. Invalid target indices, unit IDs, group slots, order modes and stale sequence numbers are not delivered to the engine and remain visible for diagnosis. An unknown callback decision is ambiguous about whether the engine mutated, so it latches the bridge instead of risking duplicate delivery.

Unit delivery is bounded by a caller-supplied maximum per tick. The bridge never drains an unbounded queue inside one frame.

## Integration boundary still open

The current xbox360/main.c is the diagnostic XAM shadow-feed/viewer, not the original Stronghold gameplay loop. The source tree does not yet provide verified call sites for the original build transaction or original per-unit order function. Therefore no fake callback is installed in main.c and the bridge is not activated automatically.

Next integration work must identify and source-lock the actual Stronghold 2001/HD runtime structures and call sites, then implement callbacks that map blueprint IDs, resource IDs, native unit IDs, movement rules and serialized MAP targets into that runtime. The existing height-only MAP adapter still lacks proven placement flags, so it cannot authorize new building placement by itself.

## Tests

test_rts_native_bridge.c covers:

- build RETRY followed by ACCEPTED, including resource reservation and commit;
- build REJECTED and resource release;
- unknown callback decisions failing closed;
- inventory-ledger divergence before and after a reported native commit, both latching the bridge;
- unit RETRY without queue removal;
- unit ACCEPTED and REJECTED acknowledgement;
- invalid MAP target rejection before callback invocation;
- bounded per-tick unit-order delivery;
- initialization refusal when either native callback is absent.

Portable host tests do not prove Xenia runtime behavior or physical Xbox 360 execution. Fast Track compiles this C17 module into the native title and runs its dedicated host regression target.
