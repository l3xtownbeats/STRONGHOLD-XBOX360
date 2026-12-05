# R2.10 — Win32 import coverage for the locked Stronghold HD executable

**Audit date:** 2026-12-05  
**Input:** the exact `Stronghold.exe` extracted from the supplied `Stronghold HD.rar`  
**Input size:** 2,787,616 bytes  
**Input SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`

## Import inventory

The verified PE32/i386 executable imports **185 symbols from 14 DLLs**. Five entries are ordinal imports and 180 are named imports.

| DLL | Imported symbols | Implemented HLE names | Current coverage |
|---|---:|---:|---:|
| KERNEL32.dll | 87 | 27 | 27/87 |
| USER32.dll | 30 | 0 | 0/30 |
| mss32.dll | 34 | 0 | 0/34 |
| binkw32.dll | 11 | 0 | 0/11 |
| WINMM.dll | 6 | 6 | 6/6 |
| WSOCK32.dll | 4 | 0 | 0/4 |
| ADVAPI32.dll | 3 | 0 | 0/3 |
| ole32.dll | 3 | 0 | 0/3 |
| comdlg32.dll | 2 | 0 | 0/2 |
| SHFOLDER.dll | 1 | 0 | 0/1 |
| DDRAW.dll | 1 | 0 | 0/1 |
| DPLAYX.dll | 1 | 0 | 0/1 |
| GDI32.dll | 1 | 0 | 0/1 |
| SHELL32.dll | 1 | 0 | 0/1 |
| **Total** | **185** | **33** | **33/185 (17.84%)** |

**152 imports remain unresolved.** An unresolved import must remain unresolved: the resolver does not bind it to a fake success handler.

## Implemented Kernel32 and WinMM surface

The generic Kernel32 registry has **24** implementations:

`GetLastError`, `SetLastError`, `GetProcessHeap`, `HeapCreate`, `HeapDestroy`, `TlsAlloc`, `TlsFree`, `TlsGetValue`, `TlsSetValue`, `GetCurrentThreadId`, `GetCurrentProcessId`, `InterlockedIncrement`, `InterlockedDecrement`, `InterlockedExchange`, `InitializeCriticalSection`, `DeleteCriticalSection`, `EnterCriticalSection`, `LeaveCriticalSection`, `HeapAlloc`, `HeapFree`, `HeapReAlloc`, `HeapSize`, `VirtualAlloc`, and `VirtualFree`.

A separate clock HLE binder registers three more Kernel32 exports: `GetTickCount`, `QueryPerformanceCounter`, and `QueryPerformanceFrequency`. It also registers all six imported WINMM exports: `timeGetTime`, `timeGetDevCaps`, `timeBeginPeriod`, `timeEndPeriod`, `timeSetEvent`, and `timeKillEvent`.

The clock layer uses an injected monotonic microsecond source. The QPC frequency is 1,000,000 ticks per second. DWORD millisecond time values wrap through 32-bit truncation. Period requests are reference-counted; the implementation does not claim that Xbox hardware timer resolution has changed merely because a guest requested a period.

## Registration and regression evidence

The host integration test combines the 24-entry Kernel32 registry with the nine-entry clock binder in one caller-owned import table and one guest dispatch table. It checks exact module/name matching, deterministic stub addresses, IAT patching, clock API dispatch, and fail-closed behaviour when an unknown import is present.

The clock tests cover the injected clock, QPC/QPF output, WINMM capability output, period accounting, timer scheduling/cancellation, missed-tick coalescing, and guest callback stack/return handling. The callback address used in the regression is bound to a synthetic host test function. That verifies the callback ABI and dispatcher path; it is **not** a translation of the original proprietary callback at guest VA `0x00467F70`.

Asset-stage CI passed on commit `be646db3b93c` for the composite registry and clock HLE tests, as well as the eight byte-verified manual integer-leaf regressions. This is host-side test evidence only.

## Remaining blockers

The HD game is not yet a playable Xbox title. The 152 unresolved imports still include:

- **USER32 (30):** windowing, message pump, dialogs, and UI compatibility.
- **Miles (34):** audio engine and callbacks.
- **Bink (11):** video playback.
- **WSOCK32, ADVAPI32, OLE32, comdlg32, SHFOLDER, GDI32, SHELL32:** remaining system services.
- **DDRAW and DPLAYX:** graphics and multiplayer interfaces.

The original timer callback at `0x00467F70` and its transitive call graph are not yet lifted; until those guest callbacks are registered, the clock timer path must fail closed rather than report a working game timer. The clock HLE module, x86 PE loader, manual leaf translations, and import registry remain outside the production `STRONGHOLD_SOURCES` list. No full Win32/DirectDraw/Miles/Bink compatibility claim, complete game XEX, Xenia gameplay pass, or physical Freeboot/RGH/JTAG acceptance is made.

The exact HD executable also does not match the pinned public pcrecomp Stronghold executable hash. Consequently, its reference function seeds and address hooks are not reused. The next static-recompilation gate is to recover and verify function boundaries from this exact HD binary, then differential-test any generated C before it is linked into Xenon runtime.
