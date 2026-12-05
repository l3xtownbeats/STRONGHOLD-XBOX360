# Stronghold HD direct-control-flow inventory

**Date:** 2026-12-05  
**Input:** the exact `Stronghold.exe` extracted from the Library archive `Stronghold HD.rar`  
**Input size:** 2,787,616 bytes  
**Input SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Tool:** GNU objdump 2.44, `-d -Mintel --section=.text`

## Results

A reproducible linear sweep of the executable `.text` section produced:

| Measurement | Result |
|---|---:|
| Decoded instruction records | 399,995 |
| Unique direct internal CALL targets | 2,576 |
| Direct internal CALL edges | 17,557 |
| Unique direct internal JMP targets | 4,988 |
| Unique conditional-branch targets | 25,080 |

The image section used by the audit is `.text` at VA `0x00401000`, size `0x001507B6`. The PE ImageBase is `0x00400000`. The PE entry point is `0x005394D4`; its first decoded instructions are `call 0x00548079` and `jmp 0x005392F4`.

## Reproduction

Run:

```sh
python3 tools/stronghold_hd_direct_call_inventory.py \
  /path/to/Stronghold.exe \
  --output build/stronghold-hd/direct-call-inventory.json
```

The script verifies the exact executable size and SHA-256, parses the PE32 section table, checks the expected executable `.text` range, invokes GNU objdump, and emits a sorted JSON inventory. It uses only Python's standard library plus GNU objdump.

Parser regression tests are in `tools/tests/test_stronghold_hd_direct_call_inventory.py` and are wired into the Native asset/TGX CI workflow.

## Interpretation and limits

This is **not** a recovered function catalog. The disassembler linearly sweeps the entire executable section; embedded jump tables, constants, padding, or other data can be decoded as instructions. A direct target observed in that sweep is therefore a candidate control-flow root, not a proven function boundary.

The 2,576 call targets must not be blindly passed as pcrecomp seed functions. The next recovery stage must validate instruction boundaries and reachability from trusted roots (the PE entry point, verified import thunks, and independently confirmed call sites), then preserve unresolved regions as unknown. Recursive-descent recovery must be performed against this exact HD executable hash; no address seeds or hooks from Stronghold 2001 or a mismatched executable are in scope.

No game function has been lifted, compiled, or executed as a result of this inventory. No proprietary executable or DLL is committed to the repository.
