# R2.22 — Kernel32 SetCurrentDirectoryA title-root bootstrap HLE (2026-12-05)

## Locked guest executable

- `Stronghold.exe`, 2,787,616 bytes.
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- PE32/i386, image base `0x00400000`.

## Startup path contract

R2.21 exposes the guest main-module path as `game:\\Stronghold.exe`. The PC startup code derives the containing directory and calls `SetCurrentDirectoryA`. The current bounded HLE accepts the two proven spellings of the title root:

- `game:\\`
- `game:/`

Both normalize to the stored current-directory value `game:\\`.

No other directory is silently accepted. Until the Xbox platform directory-existence adapter and path normalization for subdirectories are connected, non-root requests return FALSE and set `ERROR_CALL_NOT_IMPLEMENTED` (120). Guest strings are bounded and read through the guest-memory API; no guest VA is treated as a host pointer.

## Regression coverage

The Win32 registry/dispatch test verifies:
- exact `KERNEL32!SetCurrentDirectoryA` registration;
- stdcall argument cleanup and return address;
- successful root selection and stored current-directory state;
- rejection of an unverified subdirectory without corrupting the previous directory;
- LastError 120 on that fail-closed branch.

The workflow-policy test pins the export, implementation symbol and non-clock Kernel32 registry count (32).

## Import coverage and boundary

The locked PE contains 185 imports. Current HLE registration covers 32 non-clock Kernel32 APIs plus nine clock/WinMM imports: 41 bindings total, leaving 144 unresolved imports.

This does not yet implement `CreateMutexA`, file/directory attribute APIs, USER32, DirectDraw, DirectPlay, Bink, Miles or the guest scheduler. The PE/HLE runtime remains isolated from the production XEX source list; no complete-game boot, Xenia acceptance or physical RGH/JTAG test is claimed.
