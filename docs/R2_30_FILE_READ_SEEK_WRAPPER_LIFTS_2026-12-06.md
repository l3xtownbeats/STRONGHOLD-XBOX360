# R2.30 — Stronghold HD file-read and seek wrapper lifts

**Date:** 2026-12-06  
**Repository:** l3xtownbeats/STRONGHOLD-XBOX360  
**Branch:** integration/gamepad-native-v6  
**Verified source:** Stronghold.exe, 2,787,616 bytes, SHA-256 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0  
**Archive:** Stronghold HD.rar, 132,672,590 bytes, SHA-256 6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82

## Implemented exact-address lifts

The experimental host-tested guest-lift module now includes:

- 0x00535F06: HD handle-table read wrapper. Validates the index, active state, request length and destination; preserves the zero-length/non-readable fast paths; enters and leaves the per-entry critical section; delegates the actual byte read to guest target 0x00535945 using cdecl stack layout.
- 0x005425D3: resolves an HD handle-table index to its stored Win32 handle and reproduces the invalid-handle LastError/return contract.
- 0x005428A0: resolves the HD handle, calls the resolved KERNEL32!SetFilePointer IAT target at 0x00552118, uses a guest stack-local high DWORD by address, returns the resulting high/low DWORD pair in EDX:EAX, and clears the transient seek flag at handle-entry offset +4.

The read wrapper uses exact handle metadata addresses recovered from the locked PE: count at 0x016420C8, page-pointer table at 0x016420E0, 32 entries per page and 64-byte entry records. The IAT for SetLastError remains 0x005520AC.

## Regression coverage and CI evidence

The existing strict host test xbox360/tests/test_stronghold_hd_resource_lifts.c now covers:

- cdecl argument layout and return-stack ownership for 0x00535F06;
- valid read-wrapper delegation through a test-only guest stub at 0x00535945, returned byte count and guest-buffer bytes;
- zero-length and non-readable fast paths;
- invalid/special handles, oversized reads and null destination error values;
- exact handle lookup at 0x005425D3;
- SetFilePointer from current position, a non-zero high DWORD (4 GiB), invalid move method, LastError propagation and transient-flag clearing.

**CI:** GitHub Actions run 47578330692 — Native asset and TGX regression tests, exact HEAD c645a81bf1a61efb0b81a350fc04a6e248003034, conclusion **SUCCESS**. The build used -std=c17 -Wall -Wextra -Werror; stronghold_hd_resource_lifts: PASS and the complete asset/TGX host job succeeded.

## Explicit non-claims and next gate

- 0x00535945, the inner CRT-style file reader, is not yet lifted. Its exact disassembly has text/binary handling, calls to ReadFile IAT 0x0055216C, GetLastError IAT 0x00552080, the seek wrapper 0x005428A0, allocation helper 0x00539E35, and engine error/cleanup paths. The current 0x00535F06 lift intentionally fails closed if 0x00535945 is not registered. Its test stub is only a seam validating the wrapper ABI; it is not the actual reader.
- The wrappers reproduce their tested guest-visible return/LastError behavior. Internal CRT diagnostic side effects on exceptional paths (including helper 0x00536F3A and the auxiliary error bookkeeping around 0x005428A0) remain to be lifted from source rather than guessed.
- These lifts remain in the experimental host-tested module. They are not linked into the production StrongholdHD.xex, which still does not execute the original PE entry point.
- This is not a full audio/Miles runtime, a completed PE execution path, a playable port, or evidence of an Xenia/physical-console launch.

**Next implementation gate:** lift and test 0x00535945 as a separate unit, including binary/text mode, short reads, CR/LF translation, SetFilePointer and ReadFile failure semantics. Only after that should the callback stream path be integrated and tested end-to-end.
