# Stronghold HD PE32 fixed-base mapping audit

**Date:** 2026-12-05  
**Input:** the byte-verified `Stronghold.exe` extracted from `Stronghold HD.rar`  
**Executable SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`

## Verified loader-relevant facts

The actual HD executable is a PE32/i386 GUI image with:

| Field | Value |
|---|---:|
| COFF Characteristics | `0x0103` |
| ImageBase | `0x00400000` |
| AddressOfEntryPoint (RVA) | `0x001394D4` |
| Entry-point VA at preferred base | `0x005394D4` |
| SizeOfImage | `0x012AB000` |
| SectionAlignment / FileAlignment | `0x1000 / 0x1000` |
| Base Relocation Directory | RVA `0`, size `0` |
| COFF `IMAGE_FILE_RELOCS_STRIPPED` | set |

The executable has **no base-relocation table** and is marked `IMAGE_FILE_RELOCS_STRIPPED`. This is not a hypothetical loader limitation: it is present in the exact source binary hash above. A loader must map this image at its preferred base, `0x00400000`; attempting to place it at another address cannot be repaired by the existing HIGHLOW relocation implementation because there are no relocation records to apply.

The image's half-open guest virtual-address range at its preferred base is:

`[0x00400000, 0x016AB000)`

The guest address-space plan must reserve this full range before mapping the executable and must reject any overlapping runtime, heap, stack, module, or XEX-owned region. The existing `stronghold_pe32_map_image_at` path already rejects a non-preferred load base when the relocation directory is absent; preserve that fail-closed behavior.

## Entry-point observation

GNU `objdump -d -Mintel` at VA `0x005394D4` decodes the first two instructions as:

- `call 0x00548079`
- `jmp 0x005392F4`

This is a small startup transfer sequence, not evidence that the first address is a recovered C function boundary. The first genuine lift must preserve the exact instruction bytes and control flow. Do not invent a function catalog from the PE entry-point RVA alone.

## Consequences for the native port

1. **Address-space reservation is now a hard prerequisite** for mapping this exact executable. The PE mapper's preferred-base default is correct, but the Xenon runtime must provide the full range without collisions.
2. **Do not patch ImageBase or fabricate relocations.** There is no verified relocation data from which to reconstruct absolute references safely.
3. **Do not reuse upstream Stronghold function addresses or hooks.** The executable hash differs from the pinned `phys-winner/pc_decomp_strhld` input lock, even though the archived Bink and Miles DLL hashes match that project's inputs.
4. **Function recovery must be binary-specific.** Build a deterministic code/data map from this exact PE, identify reachable basic blocks from verified roots, resolve direct relative branches/calls, and keep ambiguous code/data regions unresolved until corroborated. The entry point and import thunks are verified roots; guessed prologue scanning alone is not sufficient.
5. **Before running guest code**, add a collision test proving that the fixed image range can coexist with the chosen guest stack, heap, import-stub arena, and host/XEX reservations. If it cannot, the current static-recompilation/guest-memory design needs an explicit address translation strategy, not an unsafe load-base override.

## Evidence boundary

This audit is based on the exact extracted executable bytes and PE headers plus a bounded disassembly at the entry point. It does not claim that the executable has been lifted, that any game function executes in the guest runtime, or that the image can already be mapped into the current Xenon title's address space. No proprietary executable or game asset is added to the repository.
