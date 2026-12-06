# StrongholdHD — object-pool storage-class audit (2026-12-07)

## Source identity

- Original executable: `Stronghold.exe`
- Size: 2,787,616 bytes
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- PE32/i386, ImageBase `0x00400000`

## PE section facts

The PE header declares `.data` at VA `0x00566000` with VirtualSize `0x010DD240` and SizeOfRawData `0x000DA000`. Its file-backed bytes end at `0x00640000`; its zero-fill virtual tail begins there and extends through `0x01643240` (exclusive).

The original executable object-pool base `0x00AE7178` lies inside that zero-fill virtual tail, not within file-backed raw `.data`. Its indexed span is 1,566,000 bytes, ending at `0x00C656A8` exclusive. The original PE independently addresses records with stride `0x414` (1,044 bytes), giving exactly 1,500 records with zero remainder.

## Instruction cross-check

At `0x0044DD30`, the original routine initializes a cursor to `0x00AE761A`, advances it by `0x414`, and stops at `0x00C65736`. The cursor begins at slot 1 plus offset `0x8E`; the loop covers 1,499 record steps, zero remainder. The routine reads record-relative WORD values and increments counters. This is an object iteration/aggregation path, not the missing bulk loader.

Earlier independent xrefs remain: `0x0046B8B0` passes `0x00AE7178` and `0x17E530` to a checksum helper; `0x004700F3` and `0x00470162` calculate record addresses by `index * 0x414`.

## Conclusion

The runtime object pool is statically reserved in the PE `.data` zero-fill virtual tail (BSS-like storage). This is a useful correction to any assumption that it is itself allocated by `VirtualAlloc` or `HeapAlloc`. The evidence does **not** reveal which generic MAP reader/decompressor or reconstruction pass writes the pool. No section-1015 parser or runtime change was made.

G1 remains partial; G6 remains pending; no gates close. The next investigation must identify the producer that writes the pool span before the section-1015 post-load callback.
