# Stronghold HD 1.11 — exact PE import coverage and latest build checkpoint

Date: 2026-12-06

## Exact original executable

- File: `Stronghold.exe`
- Size: 2,787,616 bytes
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- PE import records: 185 across 14 modules (180 named plus five ordinal records in the original source inventory).

## Static binding result

PCRecomp CFG workflow #72 (run `47663240178`) completed successfully, including the exact import audit step. The audit enforces both the expected record count (185) and zero unresolved bindings.

- Result: **185/185 statically bound, zero unresolved**.
- Current named HLE registry: 205 entries.
- Explicit ordinal HLE registry: 5 entries.
- Separate clock API mappings: 9 entries.
- Four WSOCK32 functions are imported by name and now have named aliases: `gethostbyname`, `gethostname`, `WSAStartup`, `WSACleanup`.
- The same WSOCK32 functions retain their explicit ordinal aliases at 52, 57, 115 and 116; `DPLAYX#1` remains separately mapped.

The four Winsock handlers are explicit offline adapters: they return the platform-unavailable path expected by the offline startup flow. They do not create a network stack or DirectPlay service.

This is static name/ordinal matching against the verified PE32 imports, **not** proof of every API's full ABI side effects. Guest DLL dependency loading, forwarded exports, module initialization/DllMain and exact original-game execution remain incomplete.

## Native build

Fast Track #5041 (run `47663462509`) completed SUCCESS on `2dc0fb5700748bc1725ab8e627f21e5092fca4ca`:

- 73 pinned source archive identities: PASS
- Smoke First: PASS
- Host tests: PASS
- Host static analysis (`-fanalyzer`): PASS
- R101 NAND/Flash safety: PASS
- XSDK/XEX2 build: PASS

Standard `StrongholdHD.xex`: 851,968 bytes; Title ID `0x53545250`; SHA-256 `02f396bd0758daded54ef6a6d6acd3c4c67adeb9fbd4cdcdde7bf291bd84429c67`.

Experimental startup slice: 892,928 bytes; SHA-256 `443fd903e73160009537feb0acf66db79897f8c818628a5bf74f4525537d5145`. It compiled in an isolated research build only and is not the standard production XEX.

## What remains open

- 627 indirect CALL sites, indexed dispatch/jump-table targets and a 3.59% .text coverage gap keep G1 open.
- Direct-call closure coverage is not equivalent to differential/production/runtime acceptance.
- Original PE entry/CRT/WinMain and complete guest DLL lifecycle are not accepted.
- No original Stronghold gameplay scene has been verified in Xenia or on Xbox 360.
- G3/Gate-B, Xenia, Release-Lock, release preparation and upload were skipped under the public repository guard.
- No playable JTAG/GOD/downloadable release or physical Freeboot/RGH acceptance is claimed.
