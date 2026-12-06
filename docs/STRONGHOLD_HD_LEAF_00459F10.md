# Stronghold HD integer leaf — 0x00459F10

**Input:** the exact `Stronghold.exe` extracted from `Stronghold HD.rar`  
**Input size:** 2,787,616 bytes  
**Input SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Guest VA:** `0x00459F10`  
**Extent:** 20 bytes, `0x00459F10–0x00459F23`  
**Direct CALL sites:** 40, found by objdump against this exact image

## Byte-verified instruction listing

| VA | Bytes | Instruction | Semantics |
|---|---|---|---|
| `00459F10` | `8B 44 24 04` | `mov eax, [esp+4]` | load first stdcall argument |
| `00459F14` | `69 C0 FA 00 00 00` | `imul eax, eax, 250` | signed 32-bit multiply, truncated to EAX |
| `00459F1A` | `8D 84 08 50 01 00 00` | `lea eax, [eax+ecx+0x150]` | add ECX and constant without changing flags |
| `00459F21` | `C2 04 00` | `ret 4` | pop return VA and remove one 4-byte argument |

The exact arithmetic is:

`EAX = (int32_t)argument * 250 + ECX + 0x150` modulo (2^{32}).

For `IMUL`, CF and OF are set together when the signed product does not fit in 32 bits. PF, AF, ZF and SF are undefined by x86 for this form; the manual translation preserves their pre-instruction values deterministically. `LEA` preserves all flags. The final `RET 4` removes the return address and then the argument dword.

## Host regression

`xbox360/stronghold_hd_lifts.c` contains an instruction-reviewed manual translation; `xbox360/tests/test_stronghold_hd_lift_00459F10.c` exercises:

- ordinary positive and negative signed inputs;
- signed multiplication overflow and CF/OF;
- preservation of the other undefined flags as a deterministic implementation choice;
- guest-memory failure at the initial MOV;
- a stack-overflow fault during `RET 4`, with EIP pointing to the exact faulting RET instruction.

The same host regression runs in Fast Track and the asset-stage test workflow. It remains a manual leaf translation, not output from pcrecomp's recursive-descent catalog/lifter. It is not linked into `STRONGHOLD_SOURCES`, is not yet dispatched by the production XEX, and does not prove that the surrounding caller set is fully recovered. The exact HD executable import surface is still 185 symbols with only 24 implemented Kernel32 HLE callbacks; unresolved imports continue to fail closed.

## Reproduction

```sh
objdump -D -Mintel --start-address=0x459F10 --stop-address=0x459F24 Stronghold.exe
objdump -d -Mintel --section=.text Stronghold.exe | grep -Ec 'call.*459f10'
```

These commands were run against the SHA-256-locked executable listed above.
