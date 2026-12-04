# REV.77 — Stronghold 1 original GM1 registry recovery

**Verified:** 2026-12-04  
**Source commit:** `71d3638a3cb9a9bb6657364efa9e4a65cb194aa9`  
**Scope:** original Stronghold 1 Windows installation input, executable-defined GM1 registration order, and resource inventory. This is separate from Crusader and from the previously audited private REV.76 source set.

## Pinned public source archives

The public `ARHIVE` directory at the pinned commit contains:

| Set | Volumes | Total physical bytes |
|---|---:|---:|
| Original Stronghold installation | 28 | 697,230,395 |
| MAP + GM1 + TGX ED reference set | 32 | 802,117,477 |
| **Both sets checked in this pass** | **60** | **1,499,347,872** |

All 60 downloaded volumes were checked against their exact Git blob SHA-1 and advertised byte length: **60/60 passed**. The archive format is RAR5. The three BINK-only volumes were not part of this 60-volume pass.

The separately named 32-volume reference set lists 999 members, including MAP/PNG/WEBM/HTML files; its listing did not expose direct `.gm1` or `.tgx` members. The original installation's InstallShield payload is the verified source for the game GM1/TGX resources used below.

## Original executable and InstallShield payload

| Input | Size | SHA-256 |
|---|---:|---|
| `Stronghold/Disk1/Stronghold.exe` | 2,232,320 bytes | `28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459` |
| `Stronghold/Disk1/data1.cab` | 22,299,166 bytes | `20025163b35a4fc4f1c05281ece6c5e073899858a0ab721651dc140defab4f30` |
| `Stronghold/Disk1/data1.hdr` | 305,732 bytes | `2b93ca3be6c63710e3bc1c49ff6cb3f66ca65808ed8f869355bbb2a8361034c9` |
| `Stronghold/Disk1/data2.cab` | 656,352,503 bytes | `33823181f77be93872a0e0358e490d7ebff1f3480143b52413c7d5ee910b52c7` |

The executable is PE32 GUI / Intel 80386. The EXE extracted directly from the installation archive and the `exe/Stronghold.exe` copy extracted from `data1.cab` have the same SHA-256.

The InstallShield cabinet was tested with Unshield 1.4: **2,854 files tested, zero errors, exit code 0**. Its inventory includes 180 GM1 files and 503 TGX files, as well as MAP, BIK, WAV and other installation resources.

## Executable-defined GM1 registry

The actual Stronghold 1 executable does **not** use the Crusader 1,000-byte filename-slot stride. The original Stronghold 1 table was measured directly from the recovered executable:

| Property | Measured result |
|---|---:|
| Registry start, file offset | `0x2178d8` |
| Alignment residue | 24 modulo 80 |
| Record stride | 80 bytes |
| Filename field | 64 bytes |
| Recovered records | 190 |
| Registered GM1 files present | 179 |
| Placeholder records | 11 |
| Cumulative picture entries | **53,509** |
| Missing non-placeholder GM1 files | **0** |
| GM1 corpus files not in this registry | `font_stronghold.gm1` |

The 11 placeholders are ten `tile_null` records and one terminal `null` record. The local GM1 corpus contains 180 files; `font_stronghold.gm1` is present in the cabinet but is not named in this executable registry. The registry scan therefore reports PASS for all non-placeholder references while recording that one unregistered corpus extra separately.

The registry order is the order recovered from the executable, not filesystem alphabetical order. Cumulative picture ranges in the report are computed from the little-endian GM1 entry count at header offset 12. The sum over the 179 registered GM1 resources is 53,509; the sum over all 180 GM1 files in the cabinet (including the unregistered extra) is 53,986.

The full ordered records and their per-file counts, cumulative ranges and source SHA-256 values are preserved in [`docs/data/STRONGHOLD1_GM_REGISTRY_REV77.json`](data/STRONGHOLD1_GM_REGISTRY_REV77.json). The source volume, executable, cabinet and 180-file GM1 hash inventory is preserved in [`docs/data/STRONGHOLD1_SOURCE_AUDIT_REV77.json`](data/STRONGHOLD1_SOURCE_AUDIT_REV77.json).

## Loose root-level GM1 files

The outer installation archive also contains three separate files under `Stronghold/gm`: `back.gm1`, `buttons.gm1`, and `font_stronghold_aa.gm1`. They are outside the InstallShield application's `App Executables/gm` corpus and must not be merged blindly with it. In particular, the loose `font_stronghold_aa.gm1` has the same size and entry count as the cabinet copy but a different SHA-256. Keep these source locations distinct until their role is established.

## Implementation and remaining acceptance gates

- `tools/research/extract_gm_picture_layout.py` now scans the measured 80-byte Stronghold 1 registry, preserves null slots, matches filename case-insensitively, and reports unregistered GM1 extras.
- `tools/tests/test_extract_gm_picture_layout.py` tests the real 80-byte record layout, case-insensitive lookup, null placeholders, a decoy string occurrence, and cumulative picture offsets.
- `docs/MAP_SECTION_SEMANTICS_RESEARCH_REV77.md` keeps the Crusader 1,000-byte structure explicitly separated from the measured Stronghold 1 80-byte table.

**Still open:** validate actual Stronghold 1 MAP section semantics and every real nonzero GFX value against this 53,509-picture registry; complete actual terrain rendering; implement buildings, units, simulation and campaign; and perform Freeboot hardware acceptance. No claim of a completed or console-tested game is made here.

## Payload handling

This report stores source identities, hashes, counts and reverse-engineered metadata, not copies of commercial game executables, GM1 images or TGX payloads. The original source archives remain in their existing public `ARHIVE` paths and are not moved, renamed, hidden or made private.
