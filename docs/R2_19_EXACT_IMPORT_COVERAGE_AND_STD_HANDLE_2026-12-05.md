# R2.19 — Exact Stronghold HD import coverage and GetStdHandle HLE (2026-12-05)

## Locked source

- Stronghold.exe: 2,787,616 bytes.
- SHA-256: 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0.
- PE32/i386, ImageBase 0x00400000, entry 0x005394D4, SizeOfImage 0x012AB000.
- The executable was extracted from the supplied RAR5 archive through libarchive; its bytes match the pinned source-lock hash.

## Import inventory

The exact PE import directory contains 185 symbols across 14 DLLs:

| DLL | Imports | Bound by current HLE | Unresolved |
|---|---:|---:|---:|
| SHFOLDER.dll | 1 | 0 | 1 |
| WSOCK32.dll | 4 | 0 | 4 |
| WINMM.dll | 6 | 6 | 0 |
| DDRAW.dll | 1 | 0 | 1 |
| DPLAYX.dll | 1 | 0 | 1 |
| KERNEL32.dll | 87 | 32 | 55 |
| USER32.dll | 30 | 0 | 30 |
| GDI32.dll | 1 | 0 | 1 |
| comdlg32.dll | 2 | 0 | 2 |
| ADVAPI32.dll | 3 | 0 | 3 |
| SHELL32.dll | 1 | 0 | 1 |
| ole32.dll | 3 | 0 | 3 |
| binkw32.dll | 11 | 0 | 11 |
| mss32.dll | 34 | 0 | 34 |
| **Total** | **185** | **38** | **147** |

The 38 bound imports are 29 registered Kernel32 APIs plus nine clock/WinMM APIs. The nine clock APIs comprise three Kernel32 functions (GetTickCount, QueryPerformanceCounter, QueryPerformanceFrequency) and all six imported WinMM functions. The import resolver continues to fail closed for the remaining 149 symbols.

## New implementation: GetStdHandle

- Added bounded standard-handle state for STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, and STD_ERROR_HANDLE.
- Added a host initialization API to seed the three handles before guest startup.
- SetStdHandle now validates the standard-handle selector, calls the platform adapter, and updates the runtime's corresponding handle only after host success.
- GetStdHandle returns the configured guest handle, returns NULL when a valid standard handle has not been configured, and returns INVALID_HANDLE_VALUE with ERROR_INVALID_PARAMETER for an unsupported selector.
- Registered KERNEL32!GetStdHandle and KERNEL32!GetCurrentProcess, bringing the non-clock Kernel32 HLE registry to 29 exports. GetCurrentProcess returns the documented pseudo-handle (HANDLE)-1.
- Added dispatch regression coverage for setting, retrieving and rejecting invalid standard-handle selectors. Workflow policy checks now pin the registry entry and export count.
- Added GetCurrentProcess, returning the documented pseudo-handle (HANDLE)-1.
- Added GetModuleHandleA for the loaded main executable. The PE load/bind path records its image base and the Stronghold.exe module name; lookup accepts NULL or a case-insensitive module basename from a guest ANSI path. Unknown modules return NULL and ERROR_MOD_NOT_FOUND. Regression tests exercise NULL, full-path, and unknown-module cases.

## Remaining boot blockers

147 imports remain unresolved. Major subsystems are still absent: USER32 (30), Miles Sound System (34), Bink (11), Winsock (4), DirectDraw (1), DirectPlay (1), and 55 Kernel32 imports. Implementations must be based on verified signatures, calling conventions, pointer semantics, host adapters and tests; no placeholder success stubs are permitted.

This import audit and GetStdHandle implementation do not establish that the complete PE loads or boots. TLS/SEH, CRT startup, file APIs, window/message handling, DirectDraw/Xenos rendering, audio/video, game instruction coverage and the actual guest scheduler remain separate integration gates.
