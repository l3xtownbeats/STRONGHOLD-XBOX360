# R2.10 — Win32 import coverage for the locked Stronghold HD executable

**Audit date:** 2026-12-05  
**Input:** the exact `Stronghold.exe` extracted from the supplied `Stronghold HD.rar`  
**Input size:** 2,787,616 bytes  
**Input SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`

## Import inventory

The verified PE32/i386 executable imports **185 symbols from 14 DLLs**: 180 name imports and five ordinal imports.

| DLL | Imported symbols | Registered handlers matching this EXE | Current coverage |
|---|---:|---:|---:|
| KERNEL32.dll | 87 | 85 | 85/87 (97.70%) |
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
| GDI32.dll | 1 | 1 | 1/1 (100%) |
| SHELL32.dll | 1 | 0 | 0/1 |
| **Total** | **185** | **123** | **123/185 (66.49%)** |

**62 imports remain unresolved.** Five are ordinal imports and 57 are named imports. Unknown imports remain unresolved; the binder does not install fake success handlers.

## Implemented HLE surface

The module-aware HLE registry contains **143 unique callbacks**: 92 KERNEL32, 49 USER32, one GDI32 and one DDRAW handler. A separate clock binder contributes nine more registrations: three KERNEL32 timing APIs and all six WINMM APIs. The two tables therefore contain 152 unique DLL/name pairs; 123 match imports in this exact executable.

Implemented areas include:

- **Process, thread and startup:** process/thread pseudo-handles and IDs; `GetModuleHandleA`/`GetModuleFileNameA` for the main EXE and four resident HLE modules; bounded `LoadLibraryA`/`FreeLibrary` reference management for KERNEL32, USER32, WINMM and DDRAW; command line, startup info, version profile and debugger query. Resident HLE DLLs report modeled `C:\Windows\System32` paths; these are guest compatibility names, not physical Xbox files. Unsupported DLLs continue to fail with `ERROR_MOD_NOT_FOUND`.
- **Memory and synchronization:** process/private heaps, VirtualAlloc/VirtualFree, TLS, interlocked operations and critical sections.
- **File and handle I/O:** `CreateDirectoryA`, `FindFirstFileA`, `FindNextFileA`, `FindClose`, CreateFileA, ReadFile, WriteFile, SetFilePointer, SetEndOfFile, FlushFileBuffers, GetFileType, CloseHandle, FileTimeToDosDateTime and standard handles. Directory enumeration uses a bounded `NtQueryDirectoryFile` cursor with separate guest and kernel handles; `CreateDirectoryA` uses the title-volume NtCreateFile backend.
- **Locale and ANSI strings:** Russian and English LCIDs; ACP/OEM code pages; GetLocaleInfoA; IsValidLocale; CompareStringA; GetStringTypeA; and LCMapStringA with bounded CP1251 handling.
- **Console and environment:** `GetConsoleMode` validates configured standard handles; `WriteConsoleA` writes bounded buffers only to configured stdout/stderr through an injected platform sink; `SetEnvironmentVariableA` mutates the bounded guest environment block; `EnumSystemLocalesA` iterates supported LCIDs through a guest stdcall callback. `TerminateProcess` exits the current process through the runtime process-exit state and rejects foreign handles.
- **Windowing and input:** all 30 imported USER32 APIs, including class/window creation, message queue, focus, cursor, paint, geometry and display-setting calls. GDI32 `GetDeviceCaps` reports the modeled Xenos display DC's 1280×720, 32-bpp true-color format and 96 logical DPI; refresh rate remains unknown until measured on hardware.
- **DirectDraw:** imported DDRAW!DirectDrawCreate, guest COM device/surface vtables, primary/backbuffer allocation, locking, flipping and an injected Xenos presentation callback.
- **Timing:** GetTickCount, QueryPerformanceCounter, QueryPerformanceFrequency, plus all six imported WINMM timer APIs.

The registry total is not an import count. Coverage above is computed by intersecting exact DLL/name pairs in the PE import inventory with the HLE registry and clock registration tables.

The clock layer uses an injected monotonic microsecond source. QPC frequency is 1,000,000 ticks per second. DWORD millisecond time wraps through 32-bit truncation. WINMM period requests are reference-counted; a guest request does not, by itself, prove that physical Xbox timer resolution changed.

## Regression evidence

Asset-stage CI run **47543780056** passed on commit **24dee642400c**. The later asset-staging regression run **47547591055** also passed on WriteConsoleA commit `dc2eeff2e5e59615e0e6cfed6e7670f5e640eaf3`; the same revision's Fast Track guard initially failed because the import-policy test still expected the previous 139-export count. Its host suite included the CP1251 locale/string APIs, all current byte-reviewed manual integer-leaf fixtures, the PE32 mapper/import tests, HLE registry/runtime, User32, DirectDraw COM device/surface, x87 raw80, WinMM and the XSDK platform-file adapter.

This is host-side test evidence only. It does not demonstrate a complete Stronghold boot, a playable game, Xenia gameplay, or execution on a physical Freeboot/RGH/JTAG console.

## Remaining blockers

The 63 unresolved imports include:

- **KERNEL32 (2):** `RtlUnwind`, `RaiseException`.
- **Miles Sound System (34):** audio engine, sample/stream playback and callback integration.
- **Bink (11):** video playback and decoding.
- **WSOCK32 (4)** and **DPLAYX (1 ordinal):** networking and multiplayer services.
- **ADVAPI32 (3), OLE32 (3), comdlg32 (2), SHFOLDER (1), SHELL32 (1):** additional system services.

The original timer callback at guest VA `0x00467F70` has a host-tested manual leaf translation, but its transitive call graph and integration into the live startup/dispatch path are not yet proven. The Win32 HLE, PE32 loader and guest CPU/dispatch bootstrap are not yet connected as a complete production guest-execution pipeline in `STRONGHOLD_SOURCES`. The current native XEX therefore must not be represented as the completed Stronghold HD port.

The next release gate is to recover and verify function boundaries from this exact HD executable, lift and differentially test reachable game code, resolve the multimedia dependencies, connect the PE32 guest startup path to the Xenon runtime, then validate the resulting XEX2 under Xenia and on the target RGH/JTAG console.
