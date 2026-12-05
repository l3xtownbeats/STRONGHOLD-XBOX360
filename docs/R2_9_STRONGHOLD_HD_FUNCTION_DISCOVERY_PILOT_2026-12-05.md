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


## Reproducible pcrecomp recovery command

The pinned pcrecomp recursive-descent disassembler and PE analyzer are now vendored under `third_party/pcrecomp/` at revision `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26` (MIT license preserved). The local preparation driver verifies the exact executable size and SHA-256 before invoking it:

```sh
python3 -m pip install -r tools/requirements-pcrecomp.txt
python3 tools/stronghold_hd_recomp_prepare.py /path/to/Stronghold.exe \
  --out-dir build/stronghold-hd-recomp
```

It emits `functions.json`, `funcs.txt` and `manifest.json` locally. The `funcs.txt` record format is compatible with the pinned CPU lifter's bounds reader. The catalog is not checked into Git and the private executable is not copied into the repository.

**Execution status:** the driver and upstream sources are committed, but the recursive-descent run has not yet been executed in this environment because Capstone/pefile are not installed. The current 317-entry objdump pilot remains only a lower-bound diagnostic. The generated C is still gated on the Xenon-specific guest-memory/CPU ABI adapter.
