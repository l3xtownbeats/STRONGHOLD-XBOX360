# Stronghold HD — entry-rooted control-flow reachability probe

**Input:** the exact Stronghold.exe extracted from the user-supplied Stronghold HD archive
**Size:** 2,787,616 bytes
**SHA-256:** 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0
**Tool:** GNU objdump 2.44
**Command:** objdump -d -Mintel --section=.text Stronghold.exe

## Verified PE layout

- PE32/i386; ImageBase 0x00400000.
- Entry point 0x005394D4.
- .text VA 0x00401000, 1,378,230 bytes.
- Linear disassembly parsed 399,995 instruction records.

## Entry-rooted result

| Metric | Result |
|---|---:|
| Reachable instruction records | 16,324 |
| Reachable instruction bytes | 47,981 |
| Share of linear instruction records | 4.081% |
| Share of .text bytes | 3.481% |
| Candidate direct CALL targets / edges | 316 / 1,034 |
| Candidate direct JMP targets / edges | 378 / 490 |
| Candidate conditional targets / edges | 1,381 / 1,851 |
| Indirect-jump terminators | 28 |

## Interpretation and limits

This bounded probe starts at the PE entry point and follows direct branches and direct calls over GNU objdump's linear-disassembly boundaries. It is not a verified CFG or function catalog. Indirect control flow, exception dispatch, jump-table dataflow, and possible linear-disassembly mistakes remain unresolved. Candidate targets are not proven function starts and must not be blindly used as lifter bounds.

No game function was lifted, no generated C was compiled, and no game execution is claimed by this report.
