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
4. **`0x00531651`–`0x00531674` — special ntdll probe.** The game probes `ntdll.dll!LdrUnloadDll`; if absent, it selects an Unicows fallback path. This is a separate early dependency, not just another static import.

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

The binary also contains explicit strings for `unicows.dll`, `security.dll`, `ntdll.dll`, and `LdrUnloadDll`. These special names must be handled according to the observed fallback/probe path; they should not be silently treated as ordinary loaded modules.

## Concrete runtime defect

The current HLE builtin-module table in `xbox360/win32_hle.c` exposes only five fake handles:

- `kernel32` = `0xE4000000`
- `user32` = `0xE4000004`
- `winmm` = `0xE4000008`
- `ddraw` = `0xE400000C`
- `gdi32` = `0xE4000010`

Those values are opaque sentinels, not guest VAs containing PE headers and export directories. The original resolver dereferences the returned module base and expects a valid PE image. Consequently even the five currently recognized modules are not sufficient for successful dynamic export resolution. The other 12 table modules are not recognized by the current builtin name table at all, so `LoadLibraryA` returns `ERROR_MOD_NOT_FOUND` for them.

This is a deterministic static incompatibility in the current HLE architecture. It blocks the original executable's dynamic API/bootstrap path before any claim of original-game startup can be made.

## Required implementation sequence

1. Replace opaque builtin handles with guest-readable, bounded PE32 export images mapped in the guest arena. Each image needs valid MZ/PE32 headers, an export directory, name/ordinal/function arrays, and function RVAs that land on guest-addressable dispatch thunks.
2. Export `GetProcAddress` from the synthetic `kernel32.dll` image and make its HLE handler resolve names and ordinals against the same module registry.
3. Make `GetModuleHandleA`, `LoadLibraryA`, `FreeLibrary`, and `GetModuleFileNameA` use the real synthetic module bases and consistent reference counts. Do not return an image base until its headers and exports are mapped and validated.
4. Implement only the actually reached dynamic exports with real semantics, starting with the Unicode/code-page/locale APIs resolved by the original loader: `GetCPInfo`, `IsValidCodePage`, `WideCharToMultiByte`, `LCMapStringW`, `GetStringTypeW`, `GetLocaleInfoW`, `CompareStringW`, `GetEnvironmentStringsW`, `FreeEnvironmentStringsW`, `CreateFileW`, and `WriteConsoleW`.
5. Implement the observed `ntdll.dll!LdrUnloadDll` probe path (or deliberately select and correctly support the Unicows fallback); do not report the loader gate closed until one complete path is exercised.
6. Add host tests that parse the synthetic images with the existing `stronghold_pe32_find_export_by_name/ordinal` routines, then test name/ordinal lookup, refcounts, unknown-module failure, forwarded-export rejection, and the exact resolver bootstrap sequence.

## Acceptance boundary

This report is static reverse-engineering evidence only. No source code was changed by this analysis, no dynamic export image has been implemented, and the original game has not been run through this resolver on host or console. The finding identifies a concrete G4 startup blocker; it does not close G1–G12 and does not constitute a playable release.
