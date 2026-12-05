# R2.21 — Kernel32 GetModuleFileNameA HLE (2026-12-05)

## Locked guest executable

- File: `Stronghold.exe`
- Size: 2,787,616 bytes
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- PE32/i386, preferred image base `0x00400000`.

## Implementation

Registered `KERNEL32!GetModuleFileNameA` as the 31st non-clock Kernel32 HLE export.

The loaded main PE image already records its guest image base and module basename. `stronghold_win32_hle_set_main_module` now also derives a bounded virtual executable path under the title's `game:\\` root (for the locked image: `game:\\Stronghold.exe`). The path and module basename are stored separately so `GetModuleHandleA` continues to compare the basename while `GetModuleFileNameA` returns a path.

The HLE implements the three-argument stdcall contract:
- accepts `hModule == NULL` or the loaded main image base;
- writes the virtual path into the guest buffer;
- returns the path length excluding NUL when the buffer is sufficient;
- on a short buffer, writes a bounded NUL-terminated prefix, returns `nSize`, and records `ERROR_INSUFFICIENT_BUFFER` (122);
- rejects a null output pointer with `ERROR_INVALID_PARAMETER` (87);
- rejects unknown module handles with `ERROR_MOD_NOT_FOUND` (126);
- performs guest-VA bounds checks for every byte written.

No raw guest VA is converted into a host pointer.

## Regression coverage

The Win32 HLE registry test now resolves the exact Kernel32 export and verifies:
- a NULL module handle returns the emulated main image path;
- stdcall return address and 12-byte argument cleanup;
- the exact `game:\\Stronghold.exe` path and returned character count;
- use of the actual loaded PE base as `hModule`;
- safe truncation and NUL termination for a four-byte destination buffer;
- `ERROR_INSUFFICIENT_BUFFER` is retained in the guest thread's LastError slot.

The workflow-policy test pins the registry symbol, implementation symbol and export count (31).

## Current coverage boundary

The locked PE has 185 imports. With 31 explicitly implemented non-clock Kernel32 exports and nine clock/WinMM exports, 40 bindings are available and 145 imports remain unresolved. The import resolver remains fail-closed for unsupported symbols.

This API is not a complete bootstrap. `SetCurrentDirectoryA`, `CreateMutexA`, file APIs, USER32 message/window calls, DirectDraw/Xenos, Miles, Bink, CRT startup and the guest execution scheduler still require separate evidence-based implementations. The guest PE/HLE runtime remains a host-tested porting component and is not yet linked into the production XEX. No full-game boot or physical-console acceptance is claimed.
