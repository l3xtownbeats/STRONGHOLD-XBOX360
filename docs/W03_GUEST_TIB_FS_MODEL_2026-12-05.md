# W03 — Guest NT_TIB and FS-relative memory model

**Date:** 2026-12-05  
**Branch:** `integration/gamepad-native-v6`  
**Verified source HEAD:** `0b54107977d9dbc4389765ddd7bf1c84458f499c`  
**Host CI:** Native asset/TGX regression run [47558635581](https://github.com/l3xtownbeats/STRONGHOLD-XBOX360/actions/runs/47558635581) — SUCCESS

## Implemented

The runtime now owns one bounded main-thread guest NT_TIB page. It is allocated from the guest memory arena, aligned to 4 KiB, kept outside the pinned Stronghold HD image range and the fixed process heap, and registered as `STRONGHOLD_GUEST_REGION_RUNTIME` before PE image mapping. If a CPU is attached before PE loading in a host-only test, the runtime creates the same bounded page and later reserves its exact address when an address-space registry becomes available.

The initialized 32-bit NT_TIB fields are:

| Offset | Field | Initial value |
|---:|---|---|
| `0x00` | `ExceptionList` | `0xFFFFFFFF` (EXCEPTION_CHAIN_END) |
| `0x04` | `StackBase` | `0` (not yet supplied by a guest scheduler) |
| `0x08` | `StackLimit` | `0` (not yet supplied by a guest scheduler) |
| `0x18` | `Self` | guest VA of this TIB |

`stronghold_win32_hle_runtime_attach_cpu` installs the TIB guest VA in `StrongholdX86CpuState.fs_base`. The value is a guest virtual address, never a host pointer.

## FS accessors

The CPU layer exposes bounded FS-relative guest memory operations for 8-, 16-, and 32-bit reads/writes. Address arithmetic is widened to 64 bits before narrowing; zero/uninitialized FS bases, 32-bit VA overflow, unmapped ranges, and invalid output pointers fail with `STATUS_ACCESS_VIOLATION`. These helpers use the existing guest-memory API and do not dereference host FS segment state.

## Regression coverage

- FS-relative 8/16/32-bit read/write round-trips.
- FS base plus offset overflow is rejected.
- A non-overflowing but unmapped FS range is rejected.
- An uninitialized FS base is rejected rather than reading guest VA zero.
- PE runtime loading reserves the TIB page before mapping the image; the test checks that the sorted address-space entries are non-overlapping and that the PE image keeps its expected base.
- CPU attachment installs the TIB base; the test checks `ExceptionList`, `Self`, intentionally unset stack limits, and a guest write/read of the exception-chain head.

CI also runs the existing dispatch, Win32 runtime, HLE, PE32, GM1/TGX, and byte-verified lift regression suites.

## Explicit scope boundary

This closes the **TIB allocation and FS:[0] memory-access prerequisite only**. It does not implement exception dispatch. In particular:

- `RaiseException` and `RtlUnwind` remain unresolved; no fake success handlers are installed.
- No `EXCEPTION_RECORD` / x86 `CONTEXT` construction or handler search/unwind is claimed.
- No MSVC scope-table handler ABI is claimed.
- Only the main guest thread has a TIB. Per-thread TIB isolation and verified guest stack bounds must be added before enabling multi-threaded exception handling.
- `StackBase` and `StackLimit` remain zero until the guest scheduler provides an actual stack mapping.

## Next W04 gates

1. Recover the exact registration-record layouts and handler ABIs from the locked PE's FS:[0] sites.
2. Add bounded, cycle-detecting exception-chain traversal against the main TIB.
3. Add nested-frame and invalid-pointer regression tests.
4. Implement search/dispatch and unwind separately; bind `RaiseException` / `RtlUnwind` only after the real handlers can be invoked with verified guest frames and restored CPU state.
