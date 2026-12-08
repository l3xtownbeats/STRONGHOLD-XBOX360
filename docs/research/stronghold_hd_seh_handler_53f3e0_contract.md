# Stronghold HD SEH handler 0x0053F3E0 — exact frame contract and observed mismatch

Date: 2026-12-08. Locked PE32: Stronghold HD 1.11, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`. Static PE disassembly plus Xenia run 48071698025; not a fix.

## Registration contract
The PE has two registrations for handler `0x0053F3E0`: the CRT frame at `0x0053F384` (installs FS:[0] = EBP-0x10 at 0x0053F3C2) and a second EH3 frame at `0x00544740`. The latter pushes state -2, scope table `0x00564168`, handler `0x0053F3E0`, previous FS:[0], encodes the scope-table pointer with the security cookie, and installs FS:[0] = EBP-0x10.

Handler prologue:
- `SUB ESP,0x14; PUSH EBX`
- `MOV EBX,[ESP+0x20]` — second ABI argument, EstablisherFrame
- `MOV ESI,[EBX+8]`
- `XOR ESI,[0x0063E8C0]`

For the 0x544740 registration, decoding [EstablisherFrame+8] must yield scope table `0x00564168`. Fault log reports EBP=0x030FFB58 and FS:[0]=0x030FFB48; therefore the active record is EBP-0x10 = 0x030FFB48.

## Observed mismatch
Run 48071698025:
```
FULL_CLOSURE_SEH_TIB fs_base=0x00001000 head=0x030FFB48/1
  stack_base=0x03100000/1 stack_limit=0x03000000/1
FULL_CLOSURE_FAULT_CONTEXT eip=0x0053F3E0 esp=0x030FFB54
  eax=0x5945404A ebx=0x0063ECC8 ecx=0x0053E8AE
  edx=0x01641BFB esi=0x02001060 edi=0x0053F036 ebp=0x030FFB58
```
EBX is the second handler argument and should be the registration-record address 0x030FFB48, but is 0x0063ECC8. The original PE baseline bytes at 0x0063ECC8+8 are zero. The handler therefore decodes zero XOR cookie 0x5945404A, then faults dereferencing [0x5945404A]. This matches the AV. Address 0x0063ECC8 is also used elsewhere as a static object/sentinel and passed to IAT 0x00552180 (KERNEL32!InterlockedIncrement); it is not the active EH3 record.

## Established vs open
Established: handler ABI, expected active frame 0x030FFB48, observed EBX 0x0063ECC8, and exact cookie-decode path to the AV.
Open: the exact dispatch/call edge that supplied the wrong second argument; whether it is dispatcher marshalling, malformed guest call frame, stack corruption, or another indirect-call path. The crash logger records state after the guest fault, so handler-entry timing must be captured directly.

Do not alter cookie/record layout or add a frame-range allowlist entry yet. Instrument immediately before dispatch: source guest VA, call_sp, all four ABI args, active FS:[0], and handler-entry stack words before executing the first instruction. Compare with the 0x544740 frame's expected scope table/cookie.
