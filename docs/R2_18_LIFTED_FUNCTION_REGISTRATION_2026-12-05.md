# R2.18 — Lifted function registration API (2026-12-05)

Added `stronghold_win32_hle_runtime_register_guest_function` as the single public registration path for recovered/pcrecomp-lifted Stronghold functions. It validates runtime state, guest VA and callback pointer, then inserts the function into the shared 1,024-entry dispatch table. Existing HLE stub addresses and previously registered guest functions are protected by the dispatch table's duplicate-address rejection.

The WinMM callback regression now registers its synthetic callback through this runtime API and verifies duplicate registration is rejected. This is an ABI/dispatch integration fixture, not a proprietary game-function lift. The runtime can now accept lifted functions without callers reaching into its internal dispatch structure.
