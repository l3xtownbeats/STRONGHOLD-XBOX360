# R2.17 — Shared lifted-code dispatch capacity and runtime timer callback test (2026-12-05)

The composed runtime previously sized its dispatch table to exactly the 33 imported HLE exports. That left no capacity for recovered Stronghold functions or guest callback targets. The runtime now reserves 1,024 dispatch entries while keeping the import-binding table limited to the 33 implemented HLE exports. This separates import coverage from the number of lifted game functions that can be registered.

The runtime regression binds a synthetic stdcall guest callback into the same dispatch table, schedules a due WinMM timer, pumps it through the runtime entry point, and verifies callback count, guest stack restoration, and source CPU preservation. The callback is an ABI fixture only; it is not presented as a lifted Stronghold routine.

The 1,024-entry limit is a bounded initial capacity, not an assertion that all game functions have been recovered. Production integration still needs a measured function catalog and a capacity policy based on the exact executable's verified call graph.
