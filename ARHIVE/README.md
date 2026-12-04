# Source archive collection

This directory preserves the original uploaded multi-volume RAR inputs without repacking or renaming individual volumes.

| Set | Files | Expected volume numbers |
|---|---:|---|
| Stronghold (original installation) | 28 | `Stronghold.part01.rar` through `Stronghold.part28.rar` |
| MAP + GM1 + TGX ED (reference assets) | 32 | `MAP + GM1 + TGX ED.part01.rar` through `part32.rar` |
| BINK videos | 3 | `binks.part1.rar` through `binks.part3.rar` |

Total: **63 volumes**. The archive files are stored as source inputs for local, lawful asset verification. CI verifies each set independently; BINK inventory is performed without extracting or publishing internal member names.

Do not unpack proprietary assets into this public repository or include them in project releases. See the root README and `tools/release/README_INSTALL.md` for the asset provenance and deployment policy.
