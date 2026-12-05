# Stronghold HD leaf lift — 0x0046B2D0

**Input executable:** `Stronghold.exe` from the supplied `Stronghold HD.rar`  
**Size:** 2,787,616 bytes  
**SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Guest VA:** `0x0046B2D0`  
**Direct CALL sites:** 4 in the locked PE32 `.text` disassembly

## Exact instruction sequence

The function initializes EDX to `0xFFFFFFFF` and EAX to zero, then compares eight DWORD fields at ECX offsets `0x6A8` through `0x6C4` in four-byte increments. Each field different from `0xFFFFFFFF` contributes one to the return count. The first active field uses `LEA EAX,[EDX+2]` to set the count to one; subsequent active fields use `ADD EAX,1`. The final `RET` does not clean up the caller's stack.

The implementation reproduces each comparison and arithmetic flag update. `LEA` leaves EFLAGS untouched; the subsequent `ADD` instructions update flags; if the final field is the sentinel, the last `CMP` flags are returned unchanged.

## Host regression

`xbox360/stronghold_hd_lifts.c` contains a bounded-memory manual translation. `xbox360/tests/test_stronghold_hd_lift_0046B2D0.c` tests empty, full and partial slot arrays, final-compare flag preservation, a fault at the first read, a fault at the third read after earlier state commits, and a fault at the final RET with the precise guest EIP/ESP.

This is a hand-reviewed integer leaf, not pcrecomp-generated output. It remains host-tested only; it is not linked into the production Xbox title or dispatched from its startup path.

## Reproduction

```sh
objdump -D -Mintel --start-address=0x0046B2D0 --stop-address=0x0046B32F Stronghold.exe
objdump -d -Mintel --section=.text Stronghold.exe | grep -Ec 'call.*0x46b2d0'
```
