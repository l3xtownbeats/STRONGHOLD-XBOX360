# R2.10 — Win32 import coverage for the locked Stronghold HD executable

**Audit date:** 2026-12-05  
**Input:** the exact `Stronghold.exe` extracted from the supplied `Stronghold HD.rar`  
**Input size:** 2,787,616 bytes  
**Input SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`

## Import inventory

The verified PE32/i386 executable imports **185 symbols from 14 DLLs**. Five entries are ordinal imports and 180 are named imports.

| DLL | Imported symbols | Registered handlers matching this EXE | Current coverage |
|---|---:|---:|---:|
| KERNEL32.dll | 87 | 68 | 68/87 (78.16%) |
| USER32.dll | 30 | 30 | 30/30 (100%) |
| mss32.dll | 34 | 0 | 0/34 |
| binkw32.dll | 11 | 0 | 0/11 |
| WINMM.dll | 6 | 6 | 6/6 (100%) |
| WSOCK32.dll | 4 | 0 | 0/4 |
| ADVAPI32.dll | 3 | 0 | 0/3 |
| ole32.dll | 3 | 0 | 0/3 |
| comdlg32.dll | 2 | 0 | 0/2 |
| SHFOLDER.dll | 1 | 0 | 0/1 |
| DDRAW.dll | 1 | 1 | 1/1 (100%) |
| DPLAYX.dll | 1 | 0 | 0/1 |
| GDI32.dll | 1 | 0 | 0/1 |
| SHELL32.dll | 1 | 0 | 0/1 |
| **Total** | **185** | **105** | **105/185 (56.76%)** |

**80 imports remain unresolved.** An unresolved import must remain unresolved: the resolver does not bind it to a fake success handler. Five unresolved entries are ordinal imports; the other 75 are named imports.

## Implemented HLE surface

The module-aware HLE registry exposes **125 callbacks**: 75 KERNEL32, 49 USER32 and one DDRAW export. A separate clock binder exposes nine more callbacks: three KERNEL32 timing APIs and all six WINMM imports. There are therefore **134 registered DLL/name pairs**. The exact intersection with this executable's import table is **105/185**; the remaining registered pairs are compatibility handlers not imported by this exact binary.

The implemented surface includes:

- **Process, thread and CRT startup:** `GetCurrentProcess`, `GetCurrentProcessId`, `GetCurrentThreadId`, `GetModuleHandleA`, `GetModuleFileNameA`, `GetCommandLineA`, `GetStartupInfoA`, `GetProcessHeap`, `GetACP`, `GetOEMCP`, `GetUserDefaultLCID`, `GetSystemDefaultLCID`, `GetVersionExA`, `IsDebuggerPresent`.
- **Heap, virtual memory and synchronization:** `HeapCreate`, `HeapDestroy`, `HeapAlloc`, `HeapFree`, `HeapReAlloc`, `HeapSize`, `VirtualAlloc`, `VirtualFree`, TLS operations, interlocked operations and critical-section operations.
- **File and handle I/O:** `CreateFileA`, `ReadFile`, `WriteFile`, `SetFilePointer`, `SetEndOfFile`, `FlushFileBuffers`, `GetFileType`, `CloseHandle`, standard-handle operations, `CreateMutexA`, `SetCurrentDirectoryA`.
- **Exceptions, system time and shutdown:** `GetSystemTimeAsFileTime`, `SetUnhandledExceptionFilter`, `UnhandledExceptionFilter`, `ExitProcess`.
- **Windowing, input and messages:** all 30 imported USER32 APIs, including `RegisterClassA`, `CreateWindowExA`, `PostMessageA`, `PostQuitMessage`, `GetMessageA`, `PeekMessageA`, `DispatchMessageA`, paint, cursor/focus, positioning and client-rectangle APIs.
- **DirectDraw:** imported `DDRAW!DirectDrawCreate`, guest COM device/surface vtables, primary/backbuffer allocation, locking, flipping, and a fail-closed Xenos presentation callback.
- **Timing:** KERNEL32 `GetTickCount`, `QueryPerformanceCounter`, `QueryPerformanceFrequency`; and all six imported WINMM APIs.

The registry count describes exported HLE adapters, not the number of imports used by Stronghold. Coverage is computed by intersecting exact DLL/name pairs from the locked executable's import inventory with the two registration tables.

The clock layer uses an injected monotonic microsecond source. The QPC frequency is 1,000,000 ticks per second. DWORD millisecond time values wrap through 32-bit truncation. Period requests are reference-counted; the implementation does not claim that Xbox hardware timer resolution has changed merely because a guest requested a period.

## Registration and regression evidence

The host integration test combines the 125-entry module-aware registry with the nine-entry clock binder in one caller-owned import table and one guest dispatch table. It checks exact module/name matching, deterministic stub addresses, IAT patching, clock API dispatch, and fail-closed behaviour when an unknown import is present.

The clock tests cover the injected clock, QPC/QPF output, WINMM capability output, period accounting, timer scheduling/cancellation, missed-tick coalescing, and guest callback stack/return handling. The callback address used in the regression is bound to a synthetic host test function. That verifies the callback ABI and dispatcher path; it is **not** a translation of the original proprietary callback at guest VA `0x00467F70`.

Asset-stage CI passed on commit `e458428791a9` for the composite registry and clock HLE tests, all 30 imported USER32 handlers, the DirectDraw COM device/surface regression, raw80 x87 regression, PE32 loader/import checks and byte-reviewed manual integer-leaf tests. This is host-side test evidence only; it does not demonstrate a full game boot or physical-console execution.

## Remaining blockers

The HD game is not yet a playable Xbox title. The 80 unresolved imports still include:

- **KERNEL32 (19):** locale conversion, file enumeration, module loading, environment and exception APIs.
- **Miles (34):** audio engine, sample/stream playback and callbacks.
- **Bink (11):** video playback and decoding.
- **WSOCK32 (4)** and **DPLAYX (1 ordinal):** networking and multiplayer services.
- **ADVAPI32 (3), OLE32 (3), comdlg32 (2), SHFOLDER (1), GDI32 (1), SHELL32 (1):** remaining system services.
- **Miles (34):** audio engine and callbacks.
- **Bink (11):** video playback.
- **WSOCK32, ADVAPI32, OLE32, comdlg32, SHFOLDER, GDI32, SHELL32:** remaining system services.
- **DDRAW and DPLAYX:** graphics and multiplayer interfaces.

The original timer callback at `0x00467F70` and its transitive call graph are not yet lifted; until those guest callbacks are registered, the clock timer path must fail closed rather than report a working game timer. The clock HLE module, x86 PE loader, manual leaf translations, and import registry remain outside the production `STRONGHOLD_SOURCES` list. No full Win32/DirectDraw/Miles/Bink compatibility claim, complete game XEX, Xenia gameplay pass, or physical Freeboot/RGH/JTAG acceptance is made.

The exact HD executable also does not match the pinned public pcrecomp Stronghold executable hash. Consequently, its reference function seeds and address hooks are not reused. The next static-recompilation gate is to recover and verify function boundaries from this exact HD binary, then differential-test any generated C before it is linked into Xenon runtime.
