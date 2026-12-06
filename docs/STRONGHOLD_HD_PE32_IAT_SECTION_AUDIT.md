# Stronghold HD PE32 import/IAT section audit

## Pinned executable

- Input: `Stronghold.exe` from the user's `Stronghold HD.rar`.
- Size: 2,787,616 bytes.
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- PE: PE32 / I386, ImageBase `0x00400000`, four sections.
- This is a static binary-structure audit; it is not evidence of guest execution.

## Section table

| Section | RVA | Mapped size | Characteristics | Read | Write | Execute |
|---|---:|---:|---:|---:|---:|---:|
| `.text` | `0x00001000` | `0x00151000` | `0x60000020` | yes | no | yes |
| `.rdata` | `0x00152000` | `0x00014000` | `0x40000040` | yes | no | no |
| `.data` | `0x00166000` | `0x010DD240` | `0xC0000040` | yes | yes | no |
| `.rsrc` | `0x01244000` | `0x00067000` | `0x40000040` | yes | no | no |

## Import and IAT directories

- Import directory: RVA `0x00164264`, size `0x12C`; it resides in `.rdata`.
- IAT data directory: RVA `0x00152000`, size `0x31C`; it resides entirely in `.rdata`.
- IAT section characteristics are `0x40000040`: readable, not writable, not executable.
- The import table has 14 DLL descriptors and 185 non-terminating thunk entries (name and ordinal imports).
- The import descriptor FirstThunk RVAs and all individual IAT slots are DWORD-aligned.
- The IAT is not writable according to PE section characteristics. A loader that patches imports must therefore treat IAT binding as a controlled loader operation; it must not reject this executable merely because the containing section lacks `IMAGE_SCN_MEM_WRITE`.

## Loader implications

1. Keep structural checks for mapped image ranges, DWORD alignment, slot bounds, and duplicate/overlapping IAT writes.
2. Do not impose a blanket writable-section requirement on `FirstThunk`. It would reject the pinned production executable.
3. The current guest-memory mapper uses a flat backing arena and the import binder writes the resolved guest stub addresses into that arena. There is no page-protection subsystem in this path yet; this audit does not claim that PE page protections are emulated.
4. The synthetic PE32 import fixture now marks its `.idata` section read-only, matching the relevant real-image condition. Its end-to-end import binding test verifies that the loader's controlled IAT patch path still works.
5. If guest page protections are later implemented, the loader needs a narrow, temporary IAT-write mechanism (or equivalent loader privilege) that preserves the section's final read-only protection. Do not silently make the whole `.rdata` section writable.

## Reproduction

The executable was extracted from the archived input using libarchive. Its extracted size and SHA-256 were checked against the pinned source identity above. PE section headers, import descriptors, thunk arrays and data-directory RVAs were parsed directly from the extracted PE bytes. No PE mutation was performed.
