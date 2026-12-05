# Stronghold HD executable identity and import inventory

**Date:** 2026-12-05  
**Source:** Library archive `Stronghold HD.rar`  
**Scope:** byte-verified extraction of the HD executable and DLLs, PE32 metadata, import inventory, and comparison against the pinned public static-recompilation input lock. No game binary or proprietary payload is added to this repository.

## Archive and executable identity

| Input | Bytes | SHA-256 | Result |
|---|---:|---|---|
| `Stronghold HD.rar` | 132,672,590 | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` | Archive hash matches the prior Library audit |
| Extracted `Stronghold.exe` | 2,787,616 | `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` | PE32/i386; does **not** match the pinned pcrecomp Stronghold input |

The pinned `phys-winner/pc_decomp_strhld` revision `3fac0075033415ba624f0e4ca87207605295a170` records this expected `Stronghold.exe` SHA-256 in `config/inputs.json`:

`8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`

The Library executable hash is different. Therefore the pinned project's Stronghold address seeds, function catalog, and address-specific hooks must **not** be reused as though they identify this HD executable. The correct next action is either to obtain the exact binary matching the pinned input lock or regenerate the lift catalog/seeds/hooks from the actual HD executable.

## PE32 metadata

- Machine: `0x014C` (i386)
- Optional-header magic: `0x010B` (PE32)
- ImageBase: `0x00400000`
- EntryPoint RVA: `0x001394D4`
- SizeOfImage: `0x012AB000`
- Section count: 4 (`.text`, `.rdata`, `.data`, `.rsrc`)
- PE timestamp field: `0x52722E95` (metadata only; not a trusted edition/version identity)

## Runtime DLL identity

| DLL | Bytes | SHA-256 | Comparison |
|---|---:|---|---|
| `binkw32.dll` | 310,835 | `ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48` | Exact match to pinned pcrecomp input |
| `Mss32.dll` | 348,160 | `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd` | Exact match to pinned pcrecomp input |
| `shfolder.dll` | 22,800 | `fd3f175e7d31a16e116616ab29c1b672ae4ed08d397fac014d1279b969af3b68` | Present in HD archive |
| `unicows.dll` | 258,352 | `f06f36fa03a5db4980c9d1120ada1d9e558515be73eff5b7cd34c48c0d9afd35` | Present in HD archive |

The Bink and Miles DLL identities match the upstream reference, but this does not make the executable's address seeds compatible.

## Exact third-party DLL export cross-check

Using the extracted DLL bytes, the executable's named imports were compared against each DLL's PE export-name table:
- `binkw32.dll`: all **11/11** imported Bink symbols resolve by exact name against 84 exported names.
- `Mss32.dll`: all **34/34** imported Miles symbols resolve by exact name against 351 exported names.
- `shfolder.dll`: imported `SHGetFolderPathA` resolves; the DLL exports both A and W variants.

This closes the name-resolution check for those 46 imports. It does not implement their semantics or prove the DLLs can be hosted on Xbox; Bink and Miles remain native service-porting work.

## Stronghold HD PE import inventory

The extracted executable has **185 imported symbols across 14 DLL descriptors**:

| Module | Imports |
|---|---:|
| `KERNEL32.dll` | 87 |
| `USER32.dll` | 30 |
| `mss32.dll` | 34 |
| `binkw32.dll` | 11 |
| `WINMM.dll` | 6 |
| `WSOCK32.dll` | 4 |
| `ADVAPI32.dll` | 3 |
| `ole32.dll` | 3 |
| `comdlg32.dll` | 2 |
| `SHFOLDER.dll` | 1 |
| `DDRAW.dll` | 1 |
| `DPLAYX.dll` | 1 |
| `GDI32.dll` | 1 |
| `SHELL32.dll` | 1 |

Several imports are ordinal-based (including WSOCK32 and DPLAYX). Their meaning must be resolved against the exact DLL export tables, not guessed from ordinal values.

## Current HLE coverage

The current host-testable HLE layers cover **33 of the executable's 185 imports by exact module/name**:

| Module | Imports in HD EXE | Registered HLE exports | Coverage |
|---|---:|---:|---:|
| `KERNEL32.dll` | 87 | 27 | 27/87 (31.0%) |
| `WINMM.dll` | 6 | 6 | 6/6 (100%) |
| All other modules | 92 | 0 | 0/92 |
| **Total** | **185** | **33** | **33/185 (17.8%)** |

The 24 non-clock Kernel32 exports are: `GetLastError`, `SetLastError`, `GetProcessHeap`, `HeapCreate`, `HeapDestroy`, `TlsAlloc`, `TlsFree`, `TlsGetValue`, `TlsSetValue`, `GetCurrentThreadId`, `GetCurrentProcessId`, `InterlockedIncrement`, `InterlockedDecrement`, `InterlockedExchange`, `InitializeCriticalSection`, `DeleteCriticalSection`, `EnterCriticalSection`, `LeaveCriticalSection`, `HeapAlloc`, `HeapFree`, `HeapReAlloc`, `HeapSize`, `VirtualAlloc`, and `VirtualFree`. These are registered by `win32_hle_registry.c`.

Three additional Kernel32 timing imports—`GetTickCount`, `QueryPerformanceCounter`, and `QueryPerformanceFrequency`—are registered by the dedicated `clock_hle.c` binder. The six WinMM imports—`timeGetDevCaps`, `timeBeginPeriod`, `timeSetEvent`, `timeKillEvent`, `timeEndPeriod`, and `timeGetTime`—are registered by the same clock binder. All nine timing imports share an injected monotonic microsecond clock; QPC frequency is 1,000,000 ticks per second.

Native asset/TGX run `47524229459` passed the Kernel32 registry integration test, the clock HLE test, and the Stronghold HD lift regressions. The registry test verifies module/name resolution, deterministic stub VAs, actual PE IAT binding, unresolved-import fail-closed behavior, and Kernel32 dispatch. The clock test exercises the clock/WinMM slice and callback scheduler. This is host-side test evidence, not full Win32/WinMM behavioral compatibility or proof that all game call patterns are covered.

The remaining 152 imports still require classification and implementation. In particular, User32 (30), Miles (34), Bink (11), WSOCK32 (4), ADVAPI32 (3), OLE32 (3), comdlg32 (2), SHFOLDER, DDRAW, DPLAYX, GDI32, and SHELL32 remain outside the current HLE coverage. Bink/Miles and DirectDraw/DirectPlay remain separate platform-porting boundaries.
## Acceptance boundary

- Archive hash and extracted executable/DLL hashes were computed from the Library source archive.
- PE metadata and import counts were parsed from the extracted executable.
- Bink/Miles DLL hashes match the pinned public input lock.
- The Stronghold executable does not match the pinned public input lock.
- No generated C from the reference project was copied.
- No Stronghold HD function has been executed by the Xbox runtime.
- No complete Win32, DirectDraw, DirectPlay, Miles, or Bink compatibility layer is claimed.
