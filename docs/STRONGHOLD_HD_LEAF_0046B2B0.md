# Stronghold HD leaf lift — 0x0046B2B0

**Input executable:** `Stronghold.exe` from the supplied `Stronghold HD.rar`  
**Size:** 2,787,616 bytes  
**SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Guest VA:** `0x0046B2B0`  
**Direct CALL sites:** 66 in the pinned PE32 `.text` disassembly

## Exact instruction sequence

| VA | Bytes | Instruction |
|---|---|---|
| `0046B2B0` | `8B 54 24 04` | `mov edx, [esp+4]` |
| `0046B2B4` | `33 C0` | `xor eax, eax` |
| `0046B2B6` | `83 BC 91 A4 06 00 00 FF` | `cmp dword ptr [ecx+edx*4+0x6A4], -1` |
| `0046B2BE` | `0F 95 C0` | `setne al` |
| `0046B2C1` | `C2 04 00` | `ret 4` |

The function reads an index from its first stdcall argument, then tests a DWORD in an object-relative table. It returns zero when the selected entry is `0xFFFFFFFF`, otherwise one. `SETNE` does not modify flags, so EFLAGS after return are those produced by the preceding `CMP`.

## Host regression

`xbox360/stronghold_hd_lifts.c` contains a manual translation that routes the indexed load and stack operations through bounded `StrongholdGuestMemory`. The test covers both BOOL outcomes, CMP flag preservation, a fault at the argument load, a fault at the indexed table read, and a fault at the final `RET 4` with precise EIP/ESP checks.

This is a hand-reviewed integer leaf, not pcrecomp-generated output. It is not linked into the production Xbox XEX or dispatched by the title yet. It does not claim the surrounding caller functions or full game are complete.

## Reproduction

```sh
objdump -D -Mintel --start-address=0x0046B2B0 --stop-address=0x0046B2C5 Stronghold.exe
objdump -d -Mintel --section=.text Stronghold.exe | grep -Ec 'call.*0x46b2b0'
```
