# Stronghold HD entry-rooted control-flow probe

**Date:** 2026-12-05  
**Input:** exact executable from Library archive `Stronghold HD.rar`  
**Executable size:** 2,787,616 bytes  
**Executable SHA-256:** `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**Disassembler:** GNU objdump 2.44, `-d -Mintel --section=.text`  
**Trusted traversal root:** PE AddressOfEntryPoint VA `0x005394D4`

## Entry-rooted probe results

A bounded traversal was run over the linear objdump instruction map. Direct CALL targets are queued as additional roots while the caller continues at its fall-through address; conditional branches queue their target and continue through fall-through; direct JMP follows only its target; returns/traps terminate a path; indirect JMPs are counted as unresolved path terminators.

| Measurement | Result |
|---|---:|
| Linear `.text` instruction records available | 399,995 |
| Entry-rooted reachable instruction records | 16,324 |
| Candidate direct internal CALL targets | 316 |
| Reachable direct CALL edges | 1,034 |
| Reachable direct JMP target addresses | 378 |
| Reachable direct JMP edges | 490 |
| Reachable conditional target addresses | 1,381 |
| Reachable conditional edges | 1,851 |
| Indirect-JMP path terminators | 28 |

The PE entrypoint's initial transfer remains `call 0x00548079; jmp 0x005392F4`. The traversal therefore follows both the startup call target and the subsequent jump target rather than assuming bytes after the initial JMP are sequentially executed.

## Reproduction

```sh
python3 tools/stronghold_hd_reachable_cfg_probe.py \
  /path/to/Stronghold.exe \
  --output build/stronghold-hd/reachable-cfg-probe.json
```

The script verifies the exact executable size/hash and the expected PE32 `.text` layout. It uses only Python's standard library and GNU objdump. Synthetic control-flow parser tests run in Native asset/TGX CI.

## Interpretation and limitations

This is a **reachability probe, not a complete CFG and not a function catalog**. It still relies on instruction boundaries produced by a linear disassembly. It does not resolve indirect calls/jumps, exception dispatch, computed jump tables, self-modifying code, or data embedded in executable sections. It also does not prove that every direct CALL target is a function entry rather than a local code label or an interior address.

The 316 CALL targets are better-scoped candidates than the full linear-sweep list, but they must still be boundary-checked before becoming pcrecomp seeds. Preserve ambiguous regions as unresolved; do not generate or execute C from guessed boundaries.

## CI evidence

Native asset/TGX CI run `47520395594` passed on branch commit `5551c196cefba86218e9afe40f4d5d138b281d27`. It includes the direct-call inventory parser tests, entry-rooted control-flow probe tests, and existing asset/TGX/GM1/MAP/PE32/x86/HLE/guest-address-space regression tests.

No Stronghold HD game function has yet been lifted and executed by the Xenon runtime. No playable XEX or physical-console launch is claimed.


## First-pass candidate-boundary triage

A separate read-only review of the first four decoded instructions at each of the 316 reachable direct CALL targets produced this heuristic distribution:

| Candidate shape | Count |
|---|---:|
| Conventional `push ebp; mov ebp,esp` frame prologue | 60 |
| Callee-saved-register push first | 69 |
| Stack allocation first | 14 |
| Jump/import thunk | 2 |
| Immediate return at target | 1 |
| Ambiguous or nonstandard entry shape | 170 |

The PE entrypoint's first call target `0x00548079` is in the conventional frame-prologue group. The 170 ambiguous targets include real-looking compiler-generated exception prologues and interior basic-block targets; a prologue-only filter would therefore be incomplete, while accepting every direct CALL target would over-seed the lifter. Treat the categories as review priorities, not validation results.
