# Stronghold HD — offline-only Winsock and DirectPlay HLE (2026-12-06)

## Scope and decision

The exact Stronghold HD PE32 import table uses four ordinal imports from `WSOCK32.dll` and ordinal 1 from `DPLAYX.dll`. The WinMain-reachable code uses these for local host-address discovery and DirectPlay setup. Static control flow shows failure paths that skip hostname lookup or leave the DirectPlay interface null. The project mandate does not require multiplayer for the first single-player milestone, so the current target uses an explicit **offline-only** compatibility mode.

This is not a socket implementation and not a DirectPlay implementation. It deliberately reports that the service is unavailable. It never returns a fake successful socket, host entry, DirectPlay interface, or COM object.

## Exact imports and caller evidence

| Import | PE binding | Caller / observed role |
|---|---|---|
| `WSOCK32.dll` ordinal 115 — `WSAStartup` | `0x00552238` | `0x00475D30`, requests Winsock 1.1 (`0x0101`) |
| `WSOCK32.dll` ordinal 57 — `gethostname` | `0x00552234` | `0x00475D30`, 0x50-byte hostname buffer |
| `WSOCK32.dll` ordinal 52 — `gethostbyname` | `0x00552230` | `0x00475D30`, resolves the local hostname |
| `WSOCK32.dll` ordinal 116 — `WSACleanup` | `0x0055223C` | `0x00475D30`, cleanup after successful startup/lookup path |
| `DPLAYX.dll` ordinal 1 — `DirectPlayCreate` | `0x00552018` | `0x00472B90`, attempts DirectPlay interface creation |

The local-address path calls `WSAStartup(0x0101, &WSADATA)`. A nonzero result skips `gethostname` and `gethostbyname`. If hostname retrieval or resolution fails, the remaining lookup is skipped. On success, the game copies up to eight IPv4 addresses and calls `WSACleanup`.

The DirectPlay helper passes provider-GUID pointer `0x0055933C`, an output-interface pointer and a null outer unknown. The provider GUID bytes decode to `5E4205C9-2491-2DB7-2C65-D111A7A80000`; its identity is unresolved and must not be assumed to be the standard TCP/IP provider. The helper queries `IID_IDirectPlay4A` only after DirectPlayCreate succeeds. Its immediate parent does not propagate helper failure.

The adjacent COM path calls `CoInitialize(NULL)` and `CoCreateInstance(CLSID_DirectPlay, ..., CLSCTX_INPROC_SERVER, IID_IDirectPlay4A, &ppv)`. A negative CoCreateInstance HRESULT takes an observed fallback path; later network consumers guard the interface pointer.

## Implemented offline HLE semantics

The registry now binds 146 named exports and five ordinal exports (151 non-clock bindings); the separate clock binder contributes nine more registrations.

| HLE | Return / output behavior | Purpose |
|---|---|---|
| `WSAStartup` | `WSASYSNOTREADY` = 10091 | Causes the observed startup failure branch |
| `gethostname` | `SOCKET_ERROR` = -1 | No hostname fabricated |
| `gethostbyname` | `NULL` | No host entry fabricated |
| `WSACleanup` | `SOCKET_ERROR` = -1 | No successful WSA startup state exists |
| `DirectPlayCreate` | `DPERR_UNAVAILABLE` = `0x887700FA`; output interface set to NULL | Provider unavailable; no fake DirectPlay object |
| `CoInitialize` | `S_OK` on first call, `S_FALSE` on repeat | Minimal COM apartment initialization |
| `CoCreateInstance` | `REGDB_E_CLASSNOTREG` = `0x80040154`; `ppv` set to NULL | DirectPlay class is not hosted |

All functions preserve the imported stdcall stack-cleanup sizes. Invalid guest pointers raise the existing guest access-violation path where output memory must be written.

## Verification

Fast Track run `47611233912`, commit `cbfdc7ddecc6ce1713364c74bb8957d909a542b8`:

- `bash tools/tests/run_hle_host_tests.sh` — **PASS**.
- Direct HLE ABI tests cover return values, stdcall stack cleanup, COM HRESULTs, null output pointers, Winsock failure behavior and DirectPlay unavailable behavior.
- Registry tests cover the two OLE32 name bindings, WSOCK32 ordinals, DPLAYX ordinal, synthetic stub offsets and clock-registry placement.
- Host `-fanalyzer` — **PASS**.
- XSDK XEX2 build — **PASS**; Title ID `0x53545250`, two import libraries, three sections.
- This test does **not** execute the original PE32 WinMain or prove that the full game reaches the menu. G3 and Gate-B asset gates remain skipped, Xenia smoke is not gameplay acceptance, and no physical-console test has been performed.

## Explicit limitations

- Multiplayer, LAN discovery, DirectPlay sessions, sockets and remote play are unsupported.
- The offline failure path is supported by static caller analysis and host HLE unit tests, but still needs validation when the real PE32 startup path is lifted and executed.
- Audio/video remain the earliest unresolved game dependencies: Miles and Bink are reached directly from the WinMain candidate.
- This change does not make the diagnostic asset-probe XEX a playable Stronghold port.
