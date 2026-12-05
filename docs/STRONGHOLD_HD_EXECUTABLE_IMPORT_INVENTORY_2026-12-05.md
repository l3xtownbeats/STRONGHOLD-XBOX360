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

The current host-testable HLE layers match **120 of the executable's 185 imports (64.86%)** by exact DLL/name:

| Module | Imports in HD EXE | Matched HLE imports | Coverage |
|---|---:|---:|---:|
| `KERNEL32.dll` | 87 | 83 | 83/87 (95.40%) |
| `USER32.dll` | 30 | 30 | 30/30 (100%) |
| `WINMM.dll` | 6 | 6 | 6/6 (100%) |
| `DDRAW.dll` | 1 | 1 | 1/1 (100%) |
| All other modules | 61 | 0 | 0/61 |
| **Total** | **185** | **120** | **120/185 (64.86%)** |

The module-aware registry contains 140 callbacks (90 KERNEL32, 49 USER32 and one DDRAW); the separate clock binder contributes nine registrations (three KERNEL32 and six WINMM APIs). The registry and clock tables therefore contain 148 unique DLL/name pairs, of which 120 match imports in this exact executable. Registry size is not itself an import-coverage measure.

Implemented areas include process/thread startup metadata and current-title termination; bounded title-root file and directory I/O; native `FindFirstFileA`/`FindNextFileA`/`FindClose` through a bounded NtQueryDirectoryFile backend with CP1251 filename conversion and retry-safe close handling; guest heaps, virtual memory, TLS, interlocked operations and critical sections; ANSI locale, CP1251 string APIs and locale enumeration; mutable process environment, console-mode queries and bounded `WriteConsoleA` output through an injected stdout/stderr sink; all 30 imported USER32 APIs; DirectDraw device/surface callbacks; and WinMM/Kernel32 timing.

**65 imports remain unresolved:** 60 named imports and five ordinal imports. They include four KERNEL32 imports, 34 Miles imports, 11 Bink imports, four WSOCK32 ordinals, one DPLAYX ordinal, and the remaining ADVAPI32, OLE32, comdlg32, SHFOLDER, GDI32 and SHELL32 imports. Unknown imports remain unresolved; the binder does not install fake success handlers.

The KERNEL32 remainder is not treated as a blanket compatibility layer. Each new export must be matched against the exact locked executable, have bounded guest-memory semantics, and receive a regression test. Ordinal imports must be resolved against the exact DLL export tables rather than guessed from ordinal values.

Latest relevant evidence:
- The current import intersection is computed from the exact 185-entry HD PE inventory, 140 registry names and nine clock registrations.
- Native asset/TGX run `47546583304` completed successfully on branch head `3e7ffc0a289e`.
- Host-side passes do not demonstrate complete game startup, Xenia gameplay, or physical Freeboot/RGH/JTAG execution.

## 2026-12-05 — GetStartupInfoA runtime regression

The native test suite now has an explicit guest-dispatch test for the existing KERNEL32!GetStartupInfoA handler:

- Validates the 68-byte x86 STARTUPINFOA size and zero-initialization of fields not populated by this runtime.
- Validates STARTF_USESTDHANDLES and all three startup handle values after the configured handles are captured.
- Validates stdcall stack cleanup and guest return-address restoration.
- Validates an out-of-range guest structure pointer reports STATUS_ACCESS_VIOLATION rather than writing outside guest memory.

Evidence: host CI run 47552683028, commit 0c7d5c86d46583570906067b087baf2475e47545, completed successfully. The log includes win32_hle_runtime: PASS; that test binary executes the new test_get_startup_info_a case.

This is a host-side HLE regression result only. It does not establish that the full Stronghold HD PE image starts, that all 185 imports are resolved, or that the game runs on Xenia or physical Xenon hardware.

## Acceptance boundary

- Archive hash and extracted executable/DLL hashes were computed from the Library source archive.
- PE metadata and import counts were parsed from the extracted executable.
- Bink/Miles DLL hashes match the pinned public input lock.
- The Stronghold executable does not match the pinned public input lock.
- No generated C from the reference project was copied.
- No Stronghold HD function has been executed by the Xbox runtime.
- No complete Win32, DirectDraw, DirectPlay, Miles, or Bink compatibility layer is claimed.
