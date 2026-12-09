# Bink video archive intake — REV.76 APEX

Date: 2026-12-04  
Source: three public repository blobs in main  
Format: RAR5 multi-volume archive

## Result

The three volumes form a structurally consistent RAR5 set. All 107/107 RAR header CRC32 checks passed. The third volume contains the terminal end-of-archive header.

| Volume | Bytes | SHA-256 | Records | Header CRC |
|---|---:|---|---:|---:|
| [binks.part1.rar](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/blob/main/binks.part1.rar) | 25,165,824 | f1fa22aeff3888dc45e36d6c0514850e7b057b55165b7d1cd9fc38c5aca37c5b | 46 | 49/49 |
| [binks.part2.rar](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/blob/main/binks.part2.rar) | 25,165,824 | 89a0040934e82a02b715bd762b8a29e3e1041af06e03e74101e029f92d9b1d96 | 1 | 4/4 |
| [binks.part3.rar](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/blob/main/binks.part3.rar) | 23,022,433 | b46d8b8ec2c4b6b8528442c3334519625ba6d9a2d20a9c79fc966fde25b577f2 | 50 + directory | 54/54 |
| **Total** | **73,354,081** | | **97 file records** | **107/107** |

Inventory: **95 unique BIK paths**, represented by 97 file records because intro.bik is split across all three volumes. Its packed segments are 10,945,029 + 25,165,638 + 2,567,308 bytes; split flags are first=19, middle=27, final=11. The unique unpacked length inferred from the archive headers is 74,163,216 bytes.

The complete path inventory and machine-readable volume manifest are in BINK_RAR5_INTAKE.json.

## Integrity boundary

This is a container/header audit, not a completed extraction audit. RAR header CRC32 values were recalculated and matched. Per-member data CRC values are present in the headers but have not been checked against decompressed bytes. No BIK payload has been extracted, decoded, transcoded, or added to the title.

The current Xbox runtime source does not expose a Bink playback path. Runtime video integration remains OPEN. Do not close M7 or R93 from this intake.

## Provenance and licensing

The source candidate is the three public blobs currently in this repository. This establishes where the files were obtained from, not original installer/media provenance or redistribution rights. Keep extracted proprietary media private. Review the decoder license before linking a Bink 1 implementation into the project.

## Method

The volume SHA-256 values cover the exact raw RAR bytes returned for the three GitHub blobs. Git blob object IDs are recorded separately in JSON and are not SHA-256 hashes of the raw file. Header CRC32 checks cover each RAR5 block header, including main and end headers; they do not cover compressed member data.
