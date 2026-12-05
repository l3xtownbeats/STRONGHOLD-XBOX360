# Stronghold HD function-discovery pilot

**Input:** Stronghold.exe, SHA-256 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0  
**Date:** 2026-12-05  
**Tool:** GNU objdump linear disassembly plus a small standard-library reachability probe.

## Measured facts

| Measurement | Result |
|---|---:|
| .text raw/code bytes | 1,378,230 (0x1507B6) |
| Linear-sweep instructions parsed | 399,995 |
| All call instructions | 18,662 |
| Direct calls | 17,567 |
| Unique direct call targets across the linear sweep | 2,584 |
| Direct branch instructions | 45,771 |
| push ebp / mov ebp, esp byte-pattern candidates | 47 |
| Hotpatch mov edi, edi / push ebp / mov ebp, esp candidates | 1 |
| Entry-point-only recursive direct-call closure | 317 candidate entries |
| Instruction bytes reached by that closure | 48,244 / 1,378,230 (3.5%) |
| Indirect jump sites reached | 9 |

## Interpretation

The entry-point-only direct-call closure is **not** an adequate function catalog. The binary is stripped, has very few classic EBP prologues, and a large part of its execution graph is not recoverable by direct calls alone. A linear sweep also decodes padding and embedded data as instructions.

Do not use the 317-entry pilot as the final lifting bounds file and do not claim that 3.5% is the final reachable-code coverage. It is a lower-bound result from a deliberately simple pilot.

## Required recovery work

1. Run pcrecomp's recursive-descent Capstone disassembler on the exact pinned executable.
2. Seed the PE entry point and every proven direct-call target.
3. Add indirect-call and stored-function-pointer recovery, including vtable scans and jump-table recovery.
4. Record unresolved ICALL/ITAIL sites and feed verified targets back as seeds.
5. Score the recovered catalog for byte coverage, overlaps, false starts and unresolved edges before lifting.
6. Only lift functions with verified bounds; preserve alias entries and shared tails rather than clamping them to the next guessed start.

The pilot confirms that a simple objdump sweep is useful for inventory but cannot replace the pcrecomp recovery pipeline.
