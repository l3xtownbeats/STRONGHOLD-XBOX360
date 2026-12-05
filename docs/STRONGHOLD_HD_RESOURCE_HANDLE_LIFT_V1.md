# Stronghold HD — paged resource-handle manager lift V1

Date: 2026-12-05

## Exact image/address model

The target remains the pinned Stronghold HD PE32 image:

- Preferred image base: `0x00400000`
- `SizeOfImage`: `0x012AB000`
- Global handle count: `0x016420C8`
- Handle page-pointer array: `0x016420E0`

The page/entry arithmetic in the lift is:

- `index >> 5`: page pointer slot (32 entries per page)
- `index & 0x1F`: entry inside a page
- `entry = page + ((index & 0x1F) << 6)`: 64-byte entry stride
- Entry word at `+0x00`: operating-system handle value
- Entry flags byte at `+0x04`: bit 0 means the slot is active
- Entry lock-init/count word at `+0x08`
- Embedded Win32 CRITICAL_SECTION at `+0x0C`

The table is dereferenced only with bounded guest-memory reads and writes.
Guest VAs are never cast to host pointers.

## Lifted functions

### `0x00535878` — cdecl resource-handle release

The lift validates the index against the global count, follows the paged
pointer table, validates the active flag, enters the per-entry critical
section, revalidates the slot, calls `0x005357E1`, leaves the critical
section, and returns with cdecl stack ownership preserved.

The special pseudo-handle `0xFFFFFFFE` is rejected. The original HD helpers
write the literal guest LastError value `9` on invalid/pseudo-handle paths;
the lift preserves that observed binary value rather than substituting the
Win32 symbolic `ERROR_INVALID_HANDLE` value `6`.

An active record whose handle word is already `0xFFFFFFFF` follows a separate
source branch: no `CloseHandle` call is made, LastError is set to literal `9`,
the active flag byte is cleared, and `0x005357E1` returns `EAX=0`.

### `0x005357E1` — OS-handle close and slot release

This lift resolves the handle from the active entry and calls the guest
`CloseHandle` IAT target. If Windows reports failure, the handle slot is
still released: the handle word becomes `0xFFFFFFFF`, the active flag byte at
`+0x04` is cleared, and the captured error is restored with `SetLastError`.

The two standard-handle slots (indices 1 and 2) are checked for a duplicate
OS handle so a shared handle is not closed twice. When the HD standard-handle
redirect flag at `0x0063EA08` is set, the matching standard handle is first
cleared through `SetStdHandle`.

The import slots used by this lift are:

- `CloseHandle`: `0x0055207C`
- `GetLastError`: `0x00552080`
- `SetLastError`: `0x005520AC`
- `SetStdHandle`: `0x005520BC`

## Win32 HLE boundary

The CPU state has a separate `win32_hle_context` pointer. During a nested
import call the adapter temporarily installs that context as `host_context`
for the HLE function, then restores the game's prior host context.

`CloseHandle` and `SetStdHandle` are callback-backed HLE operations. The
host platform must provide a real handle table and OS/Xbox handle operations.
The HLE does not pretend a generic integer is an actual host HANDLE, and it
fails closed when the callbacks are absent. Critical-section state is held in
the bounded Win32 HLE table and mirrored into the guest structure.

## Regression coverage

`xbox360/tests/test_stronghold_hd_resource_lifts.c` exercises:

- valid handle close, handle-word invalidation, and active-flag byte clearing;
- failed `CloseHandle` with preserved `GetLastError`;
- out-of-range and pseudo-handle rejection with the source-observed LastError value 9;
- standard output handle clearing through `SetStdHandle`;
- duplicate stdout/stderr handle protection;
- per-entry critical-section initialize/enter/leave and stack balance.

The Native asset/TGX regression compiles this test with
`-std=c17 -Wall -Wextra -Werror`; run `47527133119` recorded
`stronghold_hd_resource_lifts: PASS`. The Fast Track lane also compiles it
with GCC `-fanalyzer` when the workflow run is not cancelled.

## Acceptance boundary

This is a host-tested guest control-flow/HLE integration slice. The
`CloseHandle` and `SetStdHandle` callbacks in the test are fixtures; the
production Xbox handle adapter still needs mapping to the actual Xenon file,
console, and kernel handle APIs. The new source is deliberately not included
in the production `STRONGHOLD_SOURCES` list, and no physical FreeBoot/RGH/JTAG
handle, file, console, or game-launch test is claimed.
