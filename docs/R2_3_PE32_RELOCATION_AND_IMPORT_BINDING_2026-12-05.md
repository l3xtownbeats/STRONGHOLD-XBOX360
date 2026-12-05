# PE32 relocation and Win32 import-binding slice

**Date:** 2026-12-05  
**Scope:** bounded x86 PE32 loading, base relocation, import inventory, and explicit guest-stub IAT binding. This is runtime infrastructure only; it is not evidence that Stronghold HD has been lifted or executed.

## Implemented

- `stronghold_pe32_map_image_at` accepts an explicit guest load base and keeps the PE preferred ImageBase separately from the actual mapped base.
- The loader applies `IMAGE_REL_BASED_HIGHLOW` relocations and skips `IMAGE_REL_BASED_ABSOLUTE` padding entries.
- Unsupported relocation types, malformed blocks, missing relocation data for a rebased image, and out-of-range relocation targets fail closed.
- The image is assembled and relocated in a staging buffer; the caller's guest arena is updated only after validation succeeds.
- The existing `stronghold_pe32_map_image` remains a preferred-base convenience wrapper.
- `stronghold_pe32_collect_imports` enumerates imports by name and ordinal.
- `win32_imports.c` provides an explicit, caller-owned symbol table. Module and symbol comparisons are ASCII case-insensitive; module paths are reduced to basenames.
- `stronghold_win32_bind_pe_imports` resolves every symbol and validates every IAT address before writing any IAT slot. An unresolved symbol leaves the IAT unchanged.

## Regression coverage

Synthetic PE32 fixture coverage includes:
- preferred-base mapping;
- rebasing with a HIGHLOW relocation;
- ABSOLUTE padding entries;
- unsupported relocation rejection with an unchanged destination arena;
- import enumeration by name and ordinal;
- IAT binding to explicit guest stubs;
- unresolved-import transactional behavior.

The asset/TGX CI lane passed the combined PE32 mapping/import and Win32 IAT regression on commit `fe5affe3248db0d9c2e5988bd76ff4c58192eb5d` (run `47517434506`). This confirms the synthetic PE32 fixture and transactional import-binding tests, not the loading or binding of the proprietary Stronghold.exe itself. A subsequent hardening change rejects zero guest-stub VAs and adds explicit tests; CI for that exact hardening commit is tracked separately.

## Deliberate limits

- Only PE32/i386 `HIGHLOW` base relocations are implemented. Other relocation types are rejected.
- The Win32 table binds imports to caller-supplied guest stub VAs; it does not implement Windows API semantics or native Xbox host services.
- Forwarded exports, delay imports, TLS callbacks, exception/unwind metadata, loader lock semantics, DLL dependency ordering, and dynamic loading are not implemented here.
- No Stronghold HD executable has been loaded by this code; no generated C has been executed on Xenon or Xenia.
- The Library HD executable is 2,787,616 bytes with SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`; the pinned upstream `pc_decomp_strhld/config/inputs.json` expects SHA-256 `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`. The hashes differ; the exact executable identity must be reconciled before reusing address seeds/hooks or claiming reproducible lifting. See `docs/STRONGHOLD_HD_PE32_IMPORT_INVENTORY_2026-12-05.md`.

## Verified source-input follow-up

The Library `Stronghold HD.rar` was subsequently byte-verified and its `Stronghold.exe` extracted. The executable is 2,787,616 bytes with SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`; it does not match the pinned pcrecomp input hash `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`. The archive's `binkw32.dll` and `Mss32.dll` match their pinned hashes exactly. The executable's PE metadata and 185-import/14-module inventory are recorded in `docs/STRONGHOLD_HD_PE32_IMPORT_INVENTORY_2026-12-05.md`. All 11/11 Bink and 34/34 Miles imported names were also found in the matching DLL export tables; see `docs/STRONGHOLD_HD_BINK_MILES_EXPORT_MATCH_2026-12-05.md`.


## Imported API registry hardening

The explicit Win32 import registry now rejects a zero guest-stub VA at registration and refuses to resolve a manually supplied zero-valued binding. A zero IAT target would otherwise become a guest null-call rather than a meaningful API implementation. This is a fail-closed invariant; it does not add any API stub or claim API coverage.

## Next gate

1. Verify the exact legally owned HD executable and all required DLLs against a pinned SHA-256 manifest and edition/version identity.
2. Reproduce the pinned lifter's function catalogue and generated C from those exact bytes.
3. Compile a representative generated-C slice with the pinned Xenon toolchain and compare guest CPU semantics.
4. Expand the import table only from the actual executable's import inventory; do not guess Win32/Miles/Bink APIs.
