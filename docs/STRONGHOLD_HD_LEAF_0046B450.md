# Stronghold HD leaf lift — 0x0046B450

**Input executable:** `Stronghold.exe` from the supplied `Stronghold HD.rar`  
**Size:** 2,787,616 bytes  
**SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Guest VA:** `0x0046B450`  
**Direct CALL sites:** 8 in the exact locked PE32 `.text` section

## Exact behavior

The routine reads a category index from its first stdcall argument and loads the requested category key from `[index*4+0x00A0B764]`. It saves ESI, uses `0xFFFFFFFF` as the invalid handle sentinel, then checks eight object fields at `ECX+0x6A8..0x6C4`. For each non-sentinel handle it compares the corresponding global category word at `0x00A0B768..0x00A0B784` with the requested key and increments EAX only on a match.

The first match uses `LEA EAX,[ESI+2]` (ESI is -1), subsequent matches use `ADD EAX,1`. ESI is restored before the eighth category comparison, then `RET 4` performs stdcall cleanup. EFLAGS follow the last executed CMP/ADD; PUSH, POP and LEA do not alter flags.

## Host regression

`xbox360/stronghold_hd_lifts.c` contains an instruction-by-instruction manual translation using bounded guest-memory reads and the existing x86 stack/arithmetic helpers. `xbox360/tests/test_stronghold_hd_lift_0046B450.c` exercises:

- no active handles;
- all eight handles matching;
- mixed active handles and category mismatches;
- an out-of-range category-index table load;
- PUSH ESI stack-boundary failure;
- object-field read failure after saved ESI/OR/XOR commit;
- absolute category-table failure after the first object-field compare.

The test checks EAX, EDX/ESI preservation, flags, EIP, ESP, and the saved guest ESI value on fault.

This is a hand-reviewed integer leaf, not pcrecomp-generated output. It remains host-tested only; it is not linked into the production Xbox title or called by the game's boot path.

## Reproduction

```sh
objdump -D -Mintel --start-address=0x0046B450 --stop-address=0x0046B4FD Stronghold.exe
objdump -d -Mintel --section=.text Stronghold.exe | grep -Ec 'call.*0x46b450'
```
