# Stronghold HD 1.11 — dynamic API inventory and PE export contract

## Scope and evidence

This is a static source/binary cross-audit of the original executable and the current HLE implementation. It does not claim that any dynamic API has executed successfully.

Exact original executable: `Stronghold.exe`, PE32/i386, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.

The original executable's dynamic loader is described in `DYNAMIC_LOADER_RESEARCH.md`. Its custom resolver calls the game's own PE export walker, so a valid guest module base and valid export directory are prerequisites.

## Dynamic export names recovered

### Kernel32

The recovered dynamic resolution path requests these exports from `kernel32.dll`:

| Export | Reason / subsystem |
|---|---|
| `GetProcAddress` | Bootstrap: game resolves this first and stores the result in global `0x0063FDF8`. |
| `EncodePointer` | CRT pointer obfuscation; paired with `DecodePointer` for same-process round trips. |
| `DecodePointer` | Observed in full-closure run #153 during MSVC CRT/TLS bootstrap. |
| `GetCPInfo` | Code-page metadata |
| `IsValidCodePage` | Code-page validation |
| `MultiByteToWideChar` | ANSI/code-page to UTF-16 conversion |
| `WideCharToMultiByte` | UTF-16 to ANSI/code-page conversion |
| `LCMapStringW` | Unicode case/linguistic mapping |
| `GetStringTypeW` | Unicode character classification |
| `GetLocaleInfoW` | Locale metadata |
| `CompareStringW` | Locale-aware string comparison |
| `GetEnvironmentStringsW` | Unicode environment block |
| `FreeEnvironmentStringsW` | Environment block release |
| `CreateFileW` | Unicode file open/create path |
| `WriteConsoleW` | Unicode console output |

### User32

- `SetWindowLongA` — dynamically resolved window-procedure/style path.

### Ntdll special probe

- `LdrUnloadDll` — probed during early module initialization. The binary selects a Unicows fallback path if this export is unavailable. The implementation must either support this probe accurately or deliberately exercise and support the fallback; a fake success is unsafe.

The recovered call-site range for the Unicode/code-page resolution block is `0x0054E118` through `0x0054E28A`. These names are dynamically resolved. `MultiByteToWideChar` is already present in the static HLE registry; the other recovered Kernel32 exports are not yet all available through the dynamic PE export path.

## Cross-audit against current implementation

A source scan of `xbox360/win32_hle.c` and `xbox360/win32_hle_registry.c` on the audited main revision found:

- `GetProcAddress` now has an HLE implementation and named Kernel32 dispatch export. It resolves a name or low-word ordinal against an already registered mapped guest PE image, preserves case-sensitive names, validates the export through the PE parser, and returns NULL for missing or forwarded symbols. Host tests cover both lookup forms, case mismatch, invalid module handles and forwarders.
- `EncodePointer` and `DecodePointer` are exported from the synthetic Kernel32 PE image with identity semantics and the Win32 stdcall ABI. This is deliberate for the exact Stronghold 1.11 CRT path: its dynamic FLS resolver passes the raw fallback thunk `0x0053EE75` through `DecodePointer` before calling it. Host tests cover raw function-pointer preservation (`0x0053EE75`, the `TlsAlloc` stub and guest data pointer), NULL, synthetic export dispatch, and absence of FLS exports so the original Tls* fallback is selected. Pointer secrecy/obfuscation is not implemented; compatibility and valid call targets take priority. Full CRT startup execution remains the runtime acceptance test.
- `MultiByteToWideChar` is implemented and registered for CP_UTF8, Windows-1251 and the configured OEM CP437 profile. Host coverage verifies UTF-8, Russian CP1251, the undefined CP1251 byte 0x98 and CP437 byte 0x82 → U+00E9. Runtime execution by the original game's dynamic resolver and full Windows edge-case parity remain unverified.
- `GetCPInfo` and `IsValidCodePage` are now implemented and registered. The explicit supported profile is ACP 1251, OEMCP 437 and UTF-8; CPINFO max-character sizes, default byte, zero lead-byte ranges, invalid-code-page failure and the synthetic Kernel32 export names have host regression coverage.
- `WideCharToMultiByte` is now implemented and registered for the supported ACP 1251, OEMCP 437 and UTF-8 profile. It performs UTF-16 surrogate handling, exact SBCS reverse mapping, caller/default replacement, sizing calls, NUL-terminated input and strict UTF-8 validation. Host tests cover a Russian CP1251 round trip, default-character reporting, UTF-8 supplementary characters, invalid-surrogate rejection and insufficient output buffers. Best-fit/linguistic fallback parity and execution through the original resolver remain unverified.
- `GetEnvironmentStringsW` and `FreeEnvironmentStringsW` are now implemented using a stable UTF-16 MULTI_SZ snapshot converted from the title's CP1251 environment block. The pointer is a guest-heap VA, repeated acquisition is reference-counted, and release validates exact ownership before freeing. Host tests cover UTF-16 content, double-NUL termination, repeated acquisition, final free and stale-pointer rejection. The W snapshot is created on demand and is not automatically refreshed after subsequent ANSI environment mutations.
- `GetLocaleInfoW`, `LCMapStringW`, `GetStringTypeW` and `CompareStringW` are registered and implemented for the current Russian/English profile. They cover CP1251-derived Unicode locale strings, `LOCALE_RETURN_NUMBER`, basic Russian/Latin case mapping, CTYPE1 classification, and simple Unicode case-insensitive comparison. Host tests cover Russian locale text, numeric LCID, Cyrillic case mapping, C1 classes and case-insensitive comparison. Full Windows linguistic collation, sort keys, complex casing expansions, CTYPE2/CTYPE3 and complete locale-data breadth are not implemented.
- All recovered names in this Kernel32 dynamic code-page/Unicode set now have named HLE handlers and synthetic PE exports. `CreateFileW` translates UTF-16 paths through the title's CP1251 profile before the existing root-confined VFS normalizer and injected open/close callbacks; host coverage verifies normalized path routing and explicit rejection of unmappable characters. `WriteConsoleW` translates each supported WCHAR to a CP1251 byte, calls only the configured stdout/stderr sink, and reports written WCHAR counts; host coverage verifies Russian text and rejects surrogate pairs before backend invocation. These are compatibility subsets, not full Unicode filesystem or native Unicode-console implementations.
- `ntdll!LdrUnloadDll` now has a resident synthetic NTDLL export and stdcall/NTSTATUS handler with host tests; the original game's dynamic probe has not yet been observed executing.
- `SetWindowLongA` exists in the HLE source/registry, but the original game's dynamic resolver still needs a valid User32 PE export image to discover it through its custom PE walker.

The current PE helper API already has useful primitives:
- `stronghold_pe32_find_export_by_name()`
- `stronghold_pe32_find_export_by_ordinal()`
- Explicit forwarded-export rejection (`STRONGHOLD_PE32_EXPORT_FORWARDED`).
- Export-directory validation of function/name/ordinal arrays, bounds, and mapped RVAs.
- Case-sensitive name matching, matching `GetProcAddress` semantics.

These helpers operate on a `StrongholdPe32Image` descriptor for a mapped image. The runtime now installs guest-readable synthetic PE32 export images for Kernel32, User32, WinMM, DDraw, GDI32 and NTDLL before original entrypoint exposure. The images use real guest VAs with dispatch-bound function entries; `GetProcAddress` resolves names and ordinals through the same guest module registry. The original game's custom export walker still requires execution-level verification.

## Required ABI/semantic constraints

The next implementation must not replace the APIs with success-returning placeholders:

1. `GetProcAddress(HMODULE, LPCSTR)`: distinguish an ordinal pointer (high word zero) from a NUL-terminated name; return NULL and set last-error on missing/invalid symbols; return the actual guest VA only after validating the export entry. It must not return a host pointer.
2. Code-page APIs must preserve the game's Russian Windows-1251 behavior. `GetCPInfo` and `IsValidCodePage` need explicit supported-code-page policy. `MultiByteToWideChar` and `WideCharToMultiByte` must implement Windows sizing, terminator, invalid-sequence, flags, and output-buffer semantics; CP_UTF8-only behavior is insufficient.
3. Unicode locale APIs must honor the requested LCID, flags, source lengths, and Windows return conventions. A narrow ASCII-only shim would corrupt Russian text and sorting.
4. Environment block APIs must return a stable UTF-16 double-NUL-terminated guest block and free only blocks allocated by the matching API.
5. `CreateFileW` and `WriteConsoleW` are now registered compatibility subsets. Their CP1251 path/output constraints, VFS/sink ownership, and current host-test coverage are documented above; broader Unicode paths and console character sets remain unsupported.
6. `LdrUnloadDll` must use NTSTATUS semantics and consistent module reference counts; it cannot free static synthetic modules while the resolver still caches their bases.

## Minimal test matrix before enabling the resolver

- Construct synthetic PE32 module images and parse their exports using the existing PE helper.
- Name lookup: present, absent, case mismatch, empty name, unterminated guest string.
- Ordinal lookup: first/last valid ordinal, below base, beyond function table, null function RVA.
- Reject forwarded exports and every RVA outside mapped image sections.
- Validate guest module base contains readable MZ/PE32 headers and that image bounds do not overlap main image, stack, heap, import stubs, or runtime reservations.
- Synthetic Kernel32/User32/WinMM/DDraw/GDI32/NTDLL guest PE export images and the `GetProcAddress` name/ordinal dispatch path are implemented and covered by host tests. The remaining requirement is to execute the original custom export walker against those images and capture the first unresolved symbol.
- Verify the original resolver's LoadLibrary/GetModuleHandle/FreeLibrary reference-count transitions and the NTDLL/Unicows branch through the guest CPU harness.
- Add Windows-1251 round-trip tests, UTF-8 tests, invalid-sequence tests, and Win32 output-buffer sizing tests. Host coverage now includes CP1251↔UTF-16, CP437→UTF-16, UTF-8 supplementary-plane round trips, strict invalid-sequence handling and buffer sizing; full Windows edge-case/best-fit parity remains open.
- Run the original resolver path under a guest CPU harness and capture the first unresolved symbol; do not close the startup gate from static coverage alone.

## Acceptance boundary

This inventory records source-level HLE coverage and ABI constraints. CP1251, CP437 and UTF-8 byte-to-UTF-16 conversion plus `GetCPInfo`/`IsValidCodePage` have host regression coverage. `GetProcAddress` resolves mapped guest PE exports; `EncodePointer`/`DecodePointer` preserve raw guest pointers with tested identity semantics for the Stronghold CRT fallback path. The runtime installs guest-readable Kernel32/User32/WinMM/DDraw/GDI32/NTDLL images. The original game's custom resolver and entrypoint still require execution-level verification. No original-game startup/runtime gate is closed.
