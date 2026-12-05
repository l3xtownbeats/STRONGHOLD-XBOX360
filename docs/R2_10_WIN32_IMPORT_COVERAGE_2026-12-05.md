# R2.10 — Win32 import coverage for the locked Stronghold.exe (2026-12-05)

Source: `Stronghold.exe`, 2,787,616 bytes, SHA-256
`90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.

The PE32 import directory contains **185 imported symbols across 14 DLLs**: 180 name imports and 5 ordinal imports. The current implemented Kernel32 HLE surface contains 24 exact name matches; the new host-only `win32_hle_registry.c` registers those 24 callbacks into both the import table and the guest-function dispatch table.

## Import coverage

| DLL | Imported symbols | Implemented HLE |
|---|---:|---:|
| KERNEL32.dll | 87 | 24 |
| USER32.dll | 30 | 0 |
| mss32.dll | 34 | 0 |
| binkw32.dll | 11 | 0 |
| WINMM.dll | 6 | 0 |
| WSOCK32.dll | 4 (ordinal) | 0 |
| ADVAPI32.dll | 3 | 0 |
| ole32.dll | 3 | 0 |
| comdlg32.dll | 2 | 0 |
| SHFOLDER.dll | 1 | 0 |
| DDRAW.dll | 1 | 0 |
| DPLAYX.dll | 1 (ordinal) | 0 |
| GDI32.dll | 1 | 0 |
| SHELL32.dll | 1 | 0 |
| **Total** | **185** | **24** |

Current HLE coverage is **24/185 (12.97%)**. There are **161 unresolved imports**. The 24 implemented imports are:

`GetLastError`, `SetLastError`, `GetProcessHeap`, `HeapCreate`, `HeapDestroy`, `TlsAlloc`, `TlsFree`, `TlsGetValue`, `TlsSetValue`, `GetCurrentThreadId`, `GetCurrentProcessId`, `InterlockedIncrement`, `InterlockedDecrement`, `InterlockedExchange`, `InitializeCriticalSection`, `DeleteCriticalSection`, `EnterCriticalSection`, `LeaveCriticalSection`, `HeapAlloc`, `HeapFree`, `HeapReAlloc`, `HeapSize`, `VirtualAlloc`, `VirtualFree`.

## Registration contract

- The registry requires empty caller-owned import and dispatch tables with capacity for all 24 entries.
- Synthetic HLE entry addresses default to `0xF0000000`, stride 16. These are dispatch-only guest VAs; they do not need backing bytes or host-pointer aliases.
- Only implemented exports are registered. Unknown imports remain unresolved and the PE import binder fails closed rather than binding a dummy function.
- `test_win32_hle_registry.c` exercises registry creation, import lookup, nested dispatch, `GetLastError`, and stdcall stack cleanup.
- The registry and HLE modules remain host-tested experimental code and are intentionally excluded from the production Xenon XEX target.

## Critical remaining blockers

The game cannot yet pass import binding. The largest gaps are the 34 Miles Sound System exports, 11 Bink video exports, 30 User32/window/message APIs, 6 WinMM timer APIs, DirectDraw, DirectPlay, and 63 additional Kernel32 imports. In particular, DirectDrawCreate, Bink, and Miles are not optional implementation details for a complete game boot; they need explicit native graphics/audio/video adapters or verified compatibility implementations.

This report is a source-specific coverage audit, not a claim that the import table is fully resolved or that the game starts.
