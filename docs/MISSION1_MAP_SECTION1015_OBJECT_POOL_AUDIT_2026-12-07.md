# StrongholdHD — MAP section 1015 / runtime object-pool cross-reference audit

Date: 2026-12-07  
Source executable: owner-supplied `Stronghold.exe`, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
Scope: static PE32 disassembly plus six owner-supplied original MAP files. No proprietary binary payload is included in this document or the repository.

## Result

The earlier `1,566-byte × 1,000` grouping was an unsupported hypothesis and is withdrawn. The number `1000` is passed as a loader/selection bound; it does not establish a serialized record stride.

A stronger structural match is now visible in the original executable:

- MAP section `1015` (`0x03F7`) decompresses to exactly **1,566,000 bytes** in all six inspected maps.
- The original PE indexes its runtime object pool at `0x00AE7178` using **`index × 0x414`** (1,044 bytes per object record).
- The section length is exactly **`1,500 × 0x414 = 1,566,000`**, with no remainder.
- A separate PE routine checksums exactly `0x17E530` bytes (1,566,000) beginning at `0x00AE7178`.
- The MAP section-descriptor registry resolves entries into this same `0x414`-byte object-index domain.

This is a high-confidence correlation between section 1015 and the runtime object-pool layout. It is not yet proof that the loader performs a direct byte-for-byte copy from section 1015 to `0x00AE7178`; the complete loader-to-pool write path must still be followed before a production parser is implemented.

## Original PE evidence

| VA | Disassembly fact | What it establishes |
|---|---|---|
| `0x0046B8B0` | Pushes pointer `0x00AE7178` and length `0x0017E530`, then calls `0x0045C300`. | The original executable checksums 1,566,000 bytes beginning at the object-pool base. |
| `0x0045C300` | Reads the caller-supplied length and pointer; folds 32-bit words using `ADD` followed by `ROL 1`. | The callee is a buffer checksum/hash routine, not an allocator. |
| `0x004700F3–0x00470104` | Multiplies the object index by `0x414`, adds `0x00AE7178`, passes `0x414` to `0x0046CFD0`. | Runtime object addressing uses a 1,044-byte record stride and passes one whole record to the helper. |
| `0x00470162–0x0047016E` | Independently repeats `index × 0x414`, base `0x00AE7178`, and length `0x414`. | Confirms the same object-pool base and stride in a second path. |
| `0x004DEC40–0x004DECAE` | Scales an index by `0x414`; reads WORD fields at object offsets `+0x96`, `+0xC4`, and `+0xC6`. | The slots are structured records with fixed-offset fields. Their semantic names are not assigned here. |
| `0x004E5830–0x004E58A7` | Uses `0x208`-byte descriptor records; scans 100 WORD masks beginning at descriptor `+0x60`; resolves a set bit to `group × 16 + bit`. | Registry descriptors map object indices into the runtime object-pool index domain. |
| `0x004E5A20–0x004E5AB1` | Updates descriptor counts/masks and writes associated object-pool fields using `index × 0x414`. | The descriptor registry is operationally connected to the same object pool. |
| `0x004DFB8F–0x004DFBA9` | Advances a runtime object pointer by `0x414` and calls `0x004E5A20`. | A separate object-processing loop uses the same record stride. |

The loader's `0x3E8` (1000) argument remains a distinct upper-bound/selection parameter. It must not be reinterpreted as a count of 1,566-byte records.

## Six-map cross-check

Every payload below passed the inner CRC32 check after PKWARE-DCL decompression. `Nonzero 0x414 slots` counts blocks containing at least one nonzero byte; it is a byte-occupancy statistic, **not** a verified count of live gameplay entities.

| MAP | MAP bytes | Section 1015 stored bytes | CRC32 | Decompressed SHA-256 | Nonzero 0x414 slots / 1,500 |
|---|---:|---:|---|---|---:|
| mission0 | 713,666 | 20,288 | `bb8156a3` PASS | `622ebf237eef6b3486fd59f0c97e79f682b03324a80f5997def321074b2dc0d8` | 80 |
| mission1 | 685,750 | 13,990 | `b84e36c3` PASS | `8b8caa9740c5746f5de1c7745972972c53ec16dc9e51f3a258e21d0466049ecf` | 26 |
| mission2 | 416,285 | 17,232 | `55308c00` PASS | `1da5b77a95467cc832214f9562c2b6e1a324908da0e682780a528dc119dbf383` | 55 |
| mission3 | 416,339 | 15,645 | `4f0e4c98` PASS | `148d25ce50124aa3ae20eec8bf7bb4efeaefa7309e25073a4f4bc7e30314b75c` | 45 |
| mission10 | 600,819 | 34,736 | `c5ccd91f` PASS | `642df52b03dd3534d41062f2588acf5f6f919d2d4f402e37e03d87a4caa9cd7a` | 193 |
| mission17 | 811,665 | 36,950 | `e72b5438` PASS | `acc905ec04c9ee423114f5e27e614edc8cb5ec106c5b601c50079c31fbfa396a` | 205 |

All six decompressed payloads have `record_slots=1500`, `record_stride=0x414`, and zero trailing bytes after the 1,500th slot. The machine-readable JSON lists the exact nonzero slot indices and MAP source hashes.

## What is established — and what is not

**Established:** exact MAP section identity/size; CRC32 correctness for six maps; original PE object-pool base; the 0x414 record stride; exact 1,500-slot arithmetic; object-index mapping from the section descriptor registry into that pool.

**Not established:** direct deserialization/copy from section 1015 into the object pool; the meaning of every byte/field; field endianness beyond the observed x86 little-endian accesses; pointer/handle fix-ups; which nonzero records are buildings, units, resources, or other object kinds; or whether an auxiliary initialization pass transforms some fields.

Do not build a typed game-state loader or seed inventory/unit/building state from inferred meanings yet. Do not count nonzero slots as gameplay objects. No synthetic values are introduced.

## Gate and release effect

- G1 remains **partial**; this work does not resolve the outstanding indirect CALLs or `.text` coverage gap.
- G6 remains **pending**; no production data loader has consumed section 1015.
- No G1–G12 gate is closed by this audit.
- No XEX, JTAG ZIP, GOD/STFS package, Xenia gameplay run, or physical-console result is produced by this analysis.

## Next technical action

Trace the entire section-1015 load path from the original section dispatcher and descriptor table through the decompression/registration handlers to the writes that populate `0x00AE7178`. Determine whether the 1,500 records are copied directly or reconstructed. Then annotate only fields whose read/write behavior is corroborated by multiple PE sites, add a bounded parser with source fixtures and CRC checks, and keep runtime integration behind G6 until tested.