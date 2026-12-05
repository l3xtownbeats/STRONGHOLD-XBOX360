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

The asset/TGX CI lane passed the relocation-enabled PE32 test on commit `99eb2a7513bab22a000954268eff89d6ac67b894` (run `47516616741`). The subsequent combined PE32→Win32 IAT integration test and workflow command update are on commit `0f5579f0b09fd51562474f5722acd531024f1f1f`; no CI result for that exact integrated test is claimed in this note.

## Deliberate limits

- Only PE32/i386 `HIGHLOW` base relocations are implemented. Other relocation types are rejected.
- The Win32 table binds imports to caller-supplied guest stub VAs; it does not implement Windows API semantics or native Xbox host services.
- Forwarded exports, delay imports, TLS callbacks, exception/unwind metadata, loader lock semantics, DLL dependency ordering, and dynamic loading are not implemented here.
- No Stronghold HD executable has been loaded by this code; no generated C has been executed on Xenon or Xenia.
- The Library HD executable is 2,787,616 bytes with SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`; the pinned upstream `pc_decomp_strhld/config/inputs.json` expects SHA-256 `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`. The hashes differ; the exact executable identity must be reconciled before reusing address seeds/hooks or claiming reproducible lifting. See `docs/STRONGHOLD_HD_EXECUTABLE_IMPORT_INVENTORY_2026-12-05.md`.

## Verified source-input follow-up

The Library `Stronghold HD.rar` was subsequently byte-verified and its `Stronghold.exe` extracted. The executable is 2,787,616 bytes with SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`; it does not match the pinned pcrecomp input hash `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`. The archive's `binkw32.dll` and `Mss32.dll` do match their pinned hashes exactly. Full PE metadata and the 185-symbol/14-module import inventory are recorded in `docs/STRONGHOLD_HD_EXECUTABLE_IMPORT_INVENTORY_2026-12-05.md`.

## Next gate

1. Verify the exact legally owned HD executable and all required DLLs against a pinned SHA-256 manifest and edition/version identity.
2. Reproduce the pinned lifter's function catalogue and generated C from those exact bytes.
3. Compile a representative generated-C slice with the pinned Xenon toolchain and compare guest CPU semantics.
4. Expand the import table only from the actual executable's import inventory; do not guess Win32/Miles/Bink APIs.
