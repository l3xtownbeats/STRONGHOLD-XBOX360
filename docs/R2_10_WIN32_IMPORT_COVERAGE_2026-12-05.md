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
| USER32.dll | 30 | 22 | 22/30 (73.33%) |
| mss32.dll | 34 | 0 | 0/34 |
| binkw32.dll | 11 | 0 | 0/11 |
| WINMM.dll | 6 | 6 | 6/6 (100%) |
| WSOCK32.dll | 4 | 0 | 0/4 |
| ADVAPI32.dll | 3 | 0 | 0/3 |
| ole32.dll | 3 | 0 | 0/3 |
| comdlg32.dll | 2 | 0 | 0/2 |
| SHFOLDER.dll | 1 | 0 | 0/1 |
| DDRAW.dll | 1 | 0 | 0/1 |
| DPLAYX.dll | 1 | 0 | 0/1 |
| GDI32.dll | 1 | 0 | 0/1 |
| SHELL32.dll | 1 | 0 | 0/1 |
| **Total** | **185** | **96** | **96/185 (51.89%)** |

**89 imports remain unresolved.** An unresolved import must remain unresolved: the resolver does not bind it to a fake success handler. Five unresolved entries are ordinal imports; the other 84 are named imports.

## Implemented Kernel32 and WinMM surface

The generic module-aware HLE registry currently exposes **116** callbacks: 75 KERNEL32 exports and 41 USER32 exports. A separate clock binder exposes nine more callbacks: three additional KERNEL32 timing APIs and all six WINMM imports. There are therefore **125 unique registered DLL/name pairs**. The exact intersection with this executable's import table is **96/185**; the remaining registered pairs are compatibility handlers not imported by this exact binary.

The implemented surface includes:

- **Process, thread and CRT startup:** `GetCurrentProcess`, `GetCurrentProcessId`, `GetCurrentThreadId`, `GetModuleHandleA`, `GetModuleFileNameA`, `GetCommandLineA`, `GetStartupInfoA`, `GetProcessHeap`, `GetACP`, `GetOEMCP`, `GetUserDefaultLCID`, `GetSystemDefaultLCID`, `GetVersionExA`, `IsDebuggerPresent`.
- **Heap, virtual memory and synchronization:** `HeapCreate`, `HeapDestroy`, `HeapAlloc`, `HeapFree`, `HeapReAlloc`, `HeapSize`, `VirtualAlloc`, `VirtualFree`, TLS operations, interlocked operations and critical-section operations.
- **File and handle I/O:** `CreateFileA`, `ReadFile`, `WriteFile`, `SetFilePointer`, `SetEndOfFile`, `FlushFileBuffers`, `GetFileType`, `CloseHandle`, standard-handle operations, `CreateMutexA`, `SetCurrentDirectoryA`.
- **Exceptions, system time and shutdown:** `GetSystemTimeAsFileTime`, `SetUnhandledExceptionFilter`, `UnhandledExceptionFilter`, `ExitProcess`.
- **Windowing, input and messages:** 22 exact USER32 imports, including `RegisterClassA`, `CreateWindowExA`, `PostMessageA`, `PostQuitMessage`, `GetMessageA`, `PeekMessageA`, `DispatchMessageA`, cursor/focus and client-rectangle APIs.
- **Timing:** KERNEL32 `GetTickCount`, `QueryPerformanceCounter`, `QueryPerformanceFrequency`; and all six imported WINMM APIs.

The registry count describes exported HLE adapters, not the number of imports used by Stronghold. Coverage is computed by intersecting exact DLL/name pairs from the locked executable's import inventory with the two registration tables.

The clock layer uses an injected monotonic microsecond source. The QPC frequency is 1,000,000 ticks per second. DWORD millisecond time values wrap through 32-bit truncation. Period requests are reference-counted; the implementation does not claim that Xbox hardware timer resolution has changed merely because a guest requested a period.

## Registration and regression evidence

The host integration test combines the 116-entry module-aware registry with the nine-entry clock binder in one caller-owned import table and one guest dispatch table. It checks exact module/name matching, deterministic stub addresses, IAT patching, clock API dispatch, and fail-closed behaviour when an unknown import is present.

The clock tests cover the injected clock, QPC/QPF output, WINMM capability output, period accounting, timer scheduling/cancellation, missed-tick coalescing, and guest callback stack/return handling. The callback address used in the regression is bound to a synthetic host test function. That verifies the callback ABI and dispatcher path; it is **not** a translation of the original proprietary callback at guest VA `0x00467F70`.

Asset-stage CI passed on commit `94d9d5a28e58` for the composite registry and clock HLE tests, USER32 window/message/input tests including PostMessageA queue delivery, and the byte-reviewed manual integer-leaf regressions. This is host-side test evidence only.

## Remaining blockers

The HD game is not yet a playable Xbox title. The 89 unresolved imports still include:

- **KERNEL32 (19):** locale conversion, file enumeration, module loading, environment and exception APIs.
- **USER32 (8):** wait/paint, cursor, window-position, rectangle and coordinate-conversion APIs.
- **Miles (34):** audio engine and callbacks.
- **Bink (11):** video playback.
- **WSOCK32, ADVAPI32, OLE32, comdlg32, SHFOLDER, GDI32, SHELL32:** remaining system services.
- **DDRAW and DPLAYX:** graphics and multiplayer interfaces.

The original timer callback at `0x00467F70` and its transitive call graph are not yet lifted; until those guest callbacks are registered, the clock timer path must fail closed rather than report a working game timer. The clock HLE module, x86 PE loader, manual leaf translations, and import registry remain outside the production `STRONGHOLD_SOURCES` list. No full Win32/DirectDraw/Miles/Bink compatibility claim, complete game XEX, Xenia gameplay pass, or physical Freeboot/RGH/JTAG acceptance is made.

The exact HD executable also does not match the pinned public pcrecomp Stronghold executable hash. Consequently, its reference function seeds and address hooks are not reused. The next static-recompilation gate is to recover and verify function boundaries from this exact HD binary, then differential-test any generated C before it is linked into Xenon runtime.
