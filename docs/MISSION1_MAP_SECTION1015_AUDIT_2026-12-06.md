# Stronghold HD — MAP section 1015 / PE loader audit

**Date:** 2026-12-06  
**Exact source executable:** `Stronghold.exe`, 2,787,616 bytes  
**SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Image base:** `0x00400000`  
**Scope:** static x86 loader/registry xrefs plus CRC-checked metadata from six owner-supplied campaign MAP files. No game payload is committed.

## Finding

The original PE explicitly recognizes MAP section ID `0x3F7` (decimal 1015) in its section-specific dispatcher, registers it through a bounded loader call, and later searches a runtime section-descriptor registry for the same ID.

This proves that section 1015 is an actively registered runtime data section. It does **not** yet prove that its contents are a unit/building list or that each fixed-size slot is one object.

## Exact PE32 references

| VA | Instruction / behavior | Evidence boundary |
|---|---|---|
| `0x004DCB6C` | `cmp eax,0x3f7`; selects descriptor table `0x00629A28` | Section-specific schema/descriptor selection |
| `0x004E4036` | pushes section ID `0x3f7`, a caller value, bound `0x3e8` (1000), and caller pointer before `call 0x004DC9E0` | Explicit 1000 upper bound on this section loader path |
| `0x004E404F` | pushes section ID `0x3f7` then calls `0x004DCE60` | Related section initialization/registration path |
| `0x004E18D1` | pushes section ID `0x3f7` and a caller pointer before `call 0x004E72C0` | Additional section-specific use |
| `0x004E3DC6` / `0x004E3DDB` | ID `0x3f7` passed to `0x004DC9E0` and `0x004DCE60` | Additional registration/initialization use |
| `0x004E474C` | `cmp eax,0x3f7`; calls `0x004DEC40` | Runtime lookup for a loaded section descriptor |
| `0x004DEC40` | scans `0x00C7DAF4..0x00CBD08C` in `0x208`-byte strides; compares WORD at record + `0x24` with `0x3f7` | Confirms a runtime registry entry keyed by section ID; adjacent WORD field semantics unknown |

The 12 DWORDs beginning at `0x00629A28` are `[5,9,11,3,6,0,0,0,0,0,0,0]`. They are recorded only as the exact descriptor-table values; no field meanings are assigned.

## Six real campaign MAP files

All six files contain section 1015. Each block has compression flag 1, decompresses successfully, and passes its inner CRC32. The uncompressed section size is exactly **1,566,000 bytes** in every case.

| MAP | File bytes | Stored section bytes | Nonzero candidate 1,566-byte slots / 1000 |
|---|---:|---:|---:|
| mission0.map | 713,666 | 20,288 | 54 |
| mission1.map | 685,750 | 13,990 | 21 |
| mission2.map | 416,285 | 17,232 | 41 |
| mission3.map | 416,339 | 15,645 | 30 |
| mission10.map | 600,819 | 34,736 | 141 |
| mission17.map | 811,665 | 36,950 | 151 |

The size relation `1,566,000 / 1000 = 1,566` is consistent with the original loader's 1000 bound. A 1,566-byte fixed-stride interpretation is therefore a useful reverse-engineering hypothesis, not an accepted record format. Some missions also contain holes in the candidate slot range.

### Identity hashes

| MAP | MAP SHA-256 | Decompressed section 1015 SHA-256 |
|---|---|---|
| mission0.map | `ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4` | `622ebf237eef6b3486fd59f0c97e79f682b03324a80f5997def321074b2dc0d8` |
| mission1.map | `a8bcd312d6ad8ae2f500a1bab1e0f23d3dd1ae81ebe6495112ac8e3c436d3738` | `8b8caa9740c5746f5de1c7745972972c53ec16dc9e51f3a258e21d0466049ecf` |
| mission2.map | `79309e9ec0829d8c47a94302bc63ae13268b03817628ae9652428acb82bd78f9` | `1da5b77a95467cc832214f9562c2b6e1a324908da0e682780a528dc119dbf383` |
| mission3.map | `b55c8f3a9bb3e4ceef76b0a82983196764525d744ce8bb816c2cbcb8d468eb12` | `148d25ce50124aa3ae20eec8bf7bb4efeaefa7309e25073a4f4bc7e30314b75c` |
| mission10.map | `e195954d9d62b3e550b0abacc3da70e60a7c1d94109c582e3098bc83563580b6` | `642df52b03dd3534d41062f2588acf5f6f919d2d4f402e37e03d87a4caa9cd7a` |
| mission17.map | `209e27ddd99d807bcdcb03c5ba5ffdd4f96e72745ce138c6a8d530818e6ea5c3` | `acc905ec04c9ee423114f5e27e614edc8cb5ec106c5b601c50079c31fbfa396a` |

A machine-readable, metadata-only report is generated locally as `StrongholdHD_Mission1_MAP_Section1015_Audit_2026-12-06.json`; report SHA-256 `6b7ca14320026a7beb12c813b9605e31ea70c43b48170e2cc1b0006a32e3e7d3`. It contains MAP and section hashes, CRC verdicts, section offsets/sizes, and candidate slot sparsity only. No original MAP bytes are included.

## What remains unknown

- Whether each 1,566-byte candidate slot is an independent entity record, and whether empty slots are meaningful.
- Field offsets, value widths, object type, stable ID, owner, coordinates, health, build state, resource values or unit roster.
- Relationship between the 1,566-byte candidate slots and the executable's separate `0x208`-byte runtime section-descriptor registry records.
- Whether section 1015 alone describes the initial world state for Mission 1.
- The semantic mappings needed to attach `StrongholdNativeGameplayHost`, inventory, build queue and unit simulation.

## Engineering decision

Do not decode guessed fields into game state and do not invent starting resources, object types, terrain flags or units. The existing Mission 1 XEX remains a MAP-preview/controller development build with `RTS_HOST=NOT_ATTACHED`; no runtime resource promotion or gameplay gate closure follows from this audit.

**Gate effect:** none. G1/G2/G3/G4/G5/G6/G8 remain open or partial as recorded in `STATE.json`. No release authorization is implied.
