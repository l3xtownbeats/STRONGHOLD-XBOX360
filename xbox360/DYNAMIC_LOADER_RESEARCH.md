# Stronghold HD 1.11 — dynamic module/export loader blocker

## Exact executable identity

- Input: original owner-supplied `Stronghold.exe`, PE32/i386, 2,787,616 bytes.
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- All addresses below are VAs in the original preferred image base `0x00400000`.

## Reverse-engineered loader chain

The game does not rely exclusively on the OS loader's `GetProcAddress`. It contains a custom PE export walker and a custom module resolver:

1. **`0x0053136D` — PE export resolver.** It validates the supplied module base and symbol, parses the module's DOS/NT headers, reads the export directory, binary-searches the export-name array, maps the selected name ordinal to the function RVA, and returns `module_base + function_rva`. Forwarded/out-of-range addresses are rejected. This function requires the module handle to point to a readable, structurally valid PE image.
2. **`0x0053163D` — dynamic module resolver.** It searches the module table at `0x0063D8A4`, uses `GetModuleHandleA` (IAT VA `0x00552098`) for already-loaded modules, otherwise calls `LoadLibraryA` (IAT VA `0x00552144`), caches the handle with `InterlockedExchange` (IAT VA `0x005520A8`), and invokes the custom export walker. It may release a failed temporary load through `FreeLibrary` (IAT VA `0x00552090`).
3. **`0x0054E0FE`–`0x0054E11D` — bootstrap of the dynamic `GetProcAddress` pointer.** The resolver is asked to find `kernel32.dll!GetProcAddress` and write the result to global slot `0x0063FDF8`. Subsequent wrappers call this dynamically resolved pointer to look up other functions. Therefore `GetProcAddress` itself must be present in the synthetic Kernel32 export image before the rest of the dynamic API layer can work.
4. **`0x00531651`–`0x00531674` — special ntdll probe.** The game probes `ntdll.dll!LdrUnloadDll`; if absent, it selects an Unicows fallback path. Source now installs a guest-readable synthetic `ntdll.dll` and exports `LdrUnloadDll` through a host-tested stdcall/NTSTATUS HLE handler. Execution by the original custom resolver has not yet been observed.

## Dynamic module-name table

The table at `0x0063D8A4` contains 17 module-name entries (module handles are cached alongside them). The names were read from the exact executable's `.rdata`:

- `kernel32.dll`
- `user32.dll`
- `msvfw32.dll`
- `sensapi.dll`
- `oledlg.dll`
- `oleacc.dll`
- `secur32.dll`
- `avicap32.dll`
- `winspool.drv`
- `winmm.dll`
- `rasapi32.dll`
- `mpr.dll`
- `version.dll`
- `comdlg32.dll`
- `shell32.dll`
- `advapi32.dll`
- `gdi32.dll`

The binary also contains explicit strings for `unicows.dll`, `security.dll`, `ntdll.dll`, and `LdrUnloadDll`. NTDLL is now a sixth synthetic resident module; Unicows and security remain special names whose actual fallback/load paths still require validation.

## Concrete runtime defect

The current HLE builtin-module table in `xbox360/win32_hle.c` now exposes six synthetic guest-readable module images (five Win32 DLLs plus NTDLL).

- `kernel32` = `0xE4000000`
- `user32` = `0xE4000004`
- `winmm` = `0xE4000008`
- `ddraw` = `0xE400000C`
- `gdi32` = `0xE4000010`

Those values are opaque sentinels, not guest VAs containing PE headers and export directories. The original resolver dereferences the returned module base and expects a valid PE image. Consequently even the five currently recognized modules are not sufficient for successful dynamic export resolution. The other 12 table modules remain outside the builtin name table, so `LoadLibraryA` still returns `ERROR_MOD_NOT_FOUND` for them.

This is a deterministic static incompatibility in the current HLE architecture. It blocks the original executable's dynamic API/bootstrap path before any claim of original-game startup can be made.

## Required implementation sequence

1. Implemented at source/unit-test level: guest-readable PE32 export images for Kernel32/User32/WinMM/DDraw/GDI32/NTDLL.
2. Implemented at source/unit-test level: GetProcAddress name/ordinal resolution against the registered guest PE module registry with case-sensitive name matching.
3. Implemented at source/unit-test level: real module bases for GetModuleHandleA/LoadLibraryA/FreeLibrary/GetModuleFileNameA and stable resident-image reference counts.
4. Implemented at source/unit-test level for the early ntdll.dll!LdrUnloadDll probe; original custom resolver execution remains unproven.
5. Implement only actually reached dynamic exports with real semantics, starting with the Unicode/code-page/locale APIs resolved by the original loader: `GetCPInfo`, `IsValidCodePage`, `WideCharToMultiByte`, `LCMapStringW`, `GetStringTypeW`, `GetLocaleInfoW`, `CompareStringW`, `GetEnvironmentStringsW`, `FreeEnvironmentStringsW`, `CreateFileW`, and `WriteConsoleW`.
6. Handle the remaining dynamic module names and establish whether Unicows/security are required after the NTDLL probe.
7. Add execution-level tests for the original custom resolver; current host tests parse synthetic images with the existing `stronghold_pe32_find_export_by_name/ordinal` routines, then test name/ordinal lookup, refcounts, unknown-module failure, forwarded-export rejection, and the exact resolver bootstrap sequence.

## Acceptance boundary

This report combines reverse-engineering evidence with subsequent source/host-test milestones. Six synthetic module images, GetProcAddress and the NTDLL LdrUnloadDll probe are implemented and tested in the HLE host harness. The original executable's custom resolver and entrypoint have not yet been observed executing on those images; the milestone does not close G1–G12 or constitute a playable release.
