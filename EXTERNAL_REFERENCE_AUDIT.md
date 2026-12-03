

## REV.11 arithmetic corrections (2026-12-03)

The latest CI cross-check is run `47081760834` at repository revision `4c09819d0314c594d278e4a3b615f9a5d0cbece0`.

### MAP geometry is a diamond, not a 400×201 rectangle

The native `map_tiles.c` coordinate transform serializes 400 rows of lengths 2,4,...,400,400,...,2, totaling 80,400 entries. It maps these entries to 80,400 odd-parity positions in a 401×401 screen lattice. CI reports 80,000 valid pairs for each of the two diagonal offsets and 160,000 total pairs per map. The 400×201 rectangular algebra does not describe this coordinate transform; its rectangular pair prediction is 160,199, not 160,000. Do not promote `w=400,h=201` as the engine's map geometry.

### GM1 header bytes are not part of the payload-offset span

The 16-byte Image Header records form a separate array in the GM1 file, located before the payload data area. The per-entry offset and size arrays address payload bytes after this header array. In the inspected 512-entry file, the 511 adjacent payload-offset differences equal the corresponding entry sizes; the last entry ends at byte 348,888 relative to data start. Hence:

- payload data start = 88 + 5,120 + 8×512 + 16×512 = 17,496;
- total payload span = sum(entry_size) = max(entry_offset + entry_size) = 348,888;
- total file size = 17,496 + 348,888 = 366,384.

The average payload span is 681.421875 bytes. The 16-byte image headers are already included in the 17,496-byte pre-payload area; subtracting 16 from every payload span would double-count the headers. Use separate terms for payload span/size and image-header table bytes.

### Interpretation boundary

Sourcehold's overview describes 1001 as a drawing cache, 1036 as terrain roughness/patch data, and 1037 as earth/sand/grass texture data in SHC. It also cautions that most semantics reflect Crusader and may differ in Stronghold 1. This is strong cross-reference evidence for the broad M1 working model, not a definitive Stronghold 1 semantic map.

The T1 direct-index test rejects M2 (LE unique-in-range 2.422907%; BE 0.440529%). T6's OR-of-powers-of-two check is tautological for an 8-bit value and cannot establish bitfield semantics. T7 establishes spatial correlation, strongest for bit 1, but does not distinguish bit flags from a spatially coherent categorical texture. M3 remains unconfirmed. No per-bit meanings or GM1 mapping are assigned.
