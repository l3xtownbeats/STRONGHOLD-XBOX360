# StrongholdHD — MAP section 1015 load-path trace (2026-12-07)

## Scope

This follow-up continues the metadata-only analysis of the original owner-supplied `Stronghold.exe` (`SHA-256 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`) and six owner-supplied MAP files. It does not add executable or MAP payload bytes to the public repository.

The working hypothesis remains that section `1015` (uncompressed payload `1,566,000` bytes) is structurally aligned with a 1,500-slot runtime object-pool image whose records have stride `0x414` (1,044 bytes). The earlier `1,566`-byte stride hypothesis is withdrawn.

## Newly traced object-pool operations

### `0x004FE0E0` — object-slot allocation / initialization path

The function receives an object-manager `this` pointer in `ECX`, scans candidate slots beginning at `this + 0x738`, and advances by `0x414` bytes. With the observed global manager base `0x00AE6EE0`, the scan starts at `0x00AE7618`. Relative to the candidate object-pool base `0x00AE7178`, that is slot 1 plus field offset `0x8C`:

`0x00AE7178 + 1 * 0x414 + 0x8C = 0x00AE7618`.

The search is bounded by index `0x5DC` (1500); index 0 is not selected by this loop. Once a free candidate is found, the function computes `this + index*0x414`, writes type/metadata fields including offsets `+0x324`, `+0x32E`, `+0x330`, `+0x334`, `+0x34E`, `+0x350`, and `+0x352`, then calls `0x004FBCF0` for further initialization. This is positive evidence for a runtime slot allocator operating on 0x414-stride records. It is not evidence that MAP section 1015 is copied into those records.

### `0x004FE400` — record reset / cleanup path

This routine calls `0x004F5C80`, computes `index * 0x414`, performs object cleanup calls, then passes `this + index*0x414 + 0x298`, fill byte `0`, and length `0x414` to `0x0045F270`. The observed memset-style operation clears a complete 0x414-byte record. It is consistent with the same record shape, but it is a reset path, not the MAP section loader.

### `0x004E62A6` — descriptor-driven creation path

This path creates/updates a 0x208-byte descriptor, loops over requested entries, calls `0x004FE0E0` to obtain runtime slots, and then calls `0x004E5A20` to register each returned slot. This establishes a second route by which object records can be instantiated and registered. The examined call-site arguments do not identify this as the section-1015 bulk deserializer.

## Re-confirmed section-1015 callback path

- `0x004E4036` schedules section ID `0x3F7` (1015) with an argument `0x3E8` (1000) and then registers the descriptor through `0x004DCE60`.
- `0x004E72C0` walks the descriptor's mask words, maps set bits to object ordinals via `0x004E5830`, and dispatches the callback selected for the section.
- `0x004E7635` dispatches section `0x3F7` to `0x004DEB40`.
- `0x004DEB40` walks existing object ordinals, computes `index * 0x414`, reads record-relative coordinates at `+0xC4` and `+0xC6` (absolute operands `0x00AE723C` and `0x00AE723E` after applying the current base), and calls `0x0045C210` to update spatial/collision bookkeeping. It updates counters and a temporary record; it does not show a bulk payload copy into the object pool.
- `0x004DC9E0` maps section IDs to static descriptor metadata and builds/updates section-selection bookkeeping. No direct write of the 1,566,000-byte payload into `0x00AE7178` was established in the inspected body.

## Result and limits

This trace confirms that the original game has several live operations on 0x414-byte records: slot allocation, record reset, descriptor registration, and post-load spatial enumeration. It narrows the missing edge: the actual section-reader/decompressor or reconstruction pass that populates the object pool before the section-1015 callback remains unidentified.

No structure field names are assigned. Offsets `+0xC4/+0xC6` are retained as observed data accesses, not asserted as coordinates despite their use in a spatial routine. No code has been added to the runtime loader. No typed parser has been implemented. The six-map CRC evidence and the `1,500 * 0x414` arithmetic remain as previously documented.

## Gate status

- G1 RECON: partial; object record stride and consumer/allocator paths are better constrained, but loader-to-pool dataflow and remaining PE coverage are open.
- G2–G12: unchanged / pending as previously recorded.
- No playable-game, Xenia, or physical-console claim is made.

## Next investigation

Find the producer that runs before `0x004E72C0`: trace the generic section read/decompression path from its destination-buffer selection through the first writes that touch the runtime object-pool span (or prove that records are reconstructed through `0x004FE0E0` / another allocator). The next code change remains blocked until that dataflow is demonstrated.