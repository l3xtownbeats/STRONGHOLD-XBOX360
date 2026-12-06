# Exact PE32 import binding audit — 2026-12-06

Source executable: `Stronghold.exe`, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.

The PE import directory has 180 unique named imports and five ordinal imports. The live HLE registry contains an explicit ordinal table:

| Module | Ordinal | HLE entry | Semantics |
|---|---:|---|---|
| WSOCK32.dll | 52 | `stronghold_win32_hle_gethostbyname` | Offline adapter returns NULL |
| WSOCK32.dll | 57 | `stronghold_win32_hle_gethostname` | Offline adapter returns SOCKET_ERROR |
| WSOCK32.dll | 115 | `stronghold_win32_hle_wsa_startup` | Returns WSASYSNOTREADY to skip hostname probing |
| WSOCK32.dll | 116 | `stronghold_win32_hle_wsa_cleanup` | Explicit offline failure |
| DPLAYX.dll | 1 | `stronghold_win32_hle_direct_play_create` | Clears output interface and returns unavailable |

These are not fake-success bindings: no network stack or DirectPlay object is created. The adapters deliberately select the observed offline/failure paths.

Previous `tools/tests/test_live_hle_import_coverage.py` compared ordinal imports only against bundled DLL exports and therefore reported all five as unresolved even though `win32_hle_registry.c` registered them. The audit now parses the ordinal HLE table and subtracts only those exact registered pairs (or real bundled DLL ordinal exports). A regression fixture checks the five module/ordinal pairs.

The full audit is now inserted into `.github/workflows/pcrecomp-startup-closure-lift.yml` after exact PE hash verification, and the parser regression is part of mandatory Gate-A host tests.

Acceptance remains bounded: static import binding is not semantic/runtime proof for every API. Guest DLL loading, forwarded exports, DllMain and original WinMain execution remain separate open work.
