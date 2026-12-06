# Stronghold HD guest address-space reservation

**Scope:** deterministic reservation of the exact fixed-base PE32 image range before guest runtime regions are assigned.

## Verified executable constraint

The audited Stronghold HD executable has preferred ImageBase `0x00400000`, SizeOfImage `0x012AB000`, and no base-relocation directory. Its complete half-open guest VA range is therefore:

`[0x00400000, 0x016AB000)`

The loader must not relocate this executable. Any guest stack, heap, import-stub arena, runtime mapping, or module reservation intersecting this interval is a hard failure.

## Change

- Added a fixed-capacity, allocation-free guest VA interval registry.
- Reservations use 64-bit end-exclusive arithmetic, allowing an interval to end exactly at `2^32` without wraparound.
- Overlapping, zero-sized, overflowing, and invalid-kind reservations fail without changing the existing plan.
- Regions are kept sorted by start address; adjacent half-open intervals are accepted.
- Added a named helper for the audited Stronghold HD image interval.

## Regression coverage

The C17 test covers the exact HD image bounds, collision rejection, no-mutation on failed reservation, adjacent intervals, sorted insertion, invalid/overflowing ranges, and the valid upper boundary at `2^32`.

## Verification

- Local strict C17 build and execution: `guest_address_space: PASS`.
- GitHub Actions Native Asset/TGX regression run `47520045007`: **PASS**, including the new guest VA reservation test.
- The same run also passed the existing recomp CPU, guest memory, PE32, guest heap, and Win32 HLE regressions after the logical-instruction AF preservation fix.

## Integration boundary

This module establishes the reservation primitive and regression contract. It is not yet wired into the live guest loader or Xenon XEX startup path; no game-code execution or console launch is claimed. The next integration step is to make the guest runtime reserve the image first, then allocate stack, heap, import stubs, and runtime regions through this registry before PE mapping.
