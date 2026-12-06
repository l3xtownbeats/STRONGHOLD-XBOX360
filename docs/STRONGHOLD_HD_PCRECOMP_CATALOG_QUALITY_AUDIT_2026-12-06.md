# Stronghold HD 1.11 PCRecomp catalog quality audit

Date: 2026-12-06  
Source: exact HD 1.11 PE32 SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
PCRecomp: `sp00nznet/pcrecomp` revision `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26`  
CFG artifact: workflow run `47606372714`, artifact `15969636206`, ZIP SHA-256 `ef39509d2ee97cd3b438369d61d8539699d5081d75de132d4c9621be692cfb15`.

## Result

**NOT_READY_FOR_FUNCTION_LIFTING**

The recursive-descent recovery completed and produced 7,434 catalog rows, 2,059,552 recorded instructions and a reported 96.41% code-byte coverage. However, the JSON CFG is not a self-contained per-function control-flow representation for a material subset of rows. This is a quality gate, not a disassembler crash.

| Entry kind | Rows | Rows with blocks outside declared extent | Out-of-range block records | Rows with out-of-range instruction addresses | Out-of-range instruction records |
|---|---:|---:|---:|---:|---:|
| start | 4,168 | 569 (13.65%) | 22,812 | 569 | 118,963 |
| alias | 3,266 | 2,089 (63.96%) | 239,786 | 2,089 | 1,199,741 |

Additional catalog structure:
- 67,940 unique basic-block start addresses.
- 21,527 block-start addresses are owned by more than one catalog row.
- One block-start address is referenced by as many as 139 catalog rows.
- 3,232,120 bytes are the sum of all declared row sizes, including overlapping aliases; this must not be interpreted as unique code coverage.

## Startup-chain boundary audit

| VA | Candidate | Kind | Declared bytes | CFG blocks | CFG instructions | Blocks outside extent | Instructions outside extent |
|---|---|---|---:|---:|---:|---:|---:|
| `0x005394D4` | PE AddressOfEntryPoint | start | 10 | 28 | 135 | 27 | 133 |
| `0x005392F4` | CRT startup candidate | start | 397 | 27 | 133 | 3 | 6 |
| `0x00530960` | WinMain candidate | start | 2,032 | 83 | 523 | 5 | 36 |
| `0x00548079` | security-cookie startup candidate | start | 148 | 9 | 52 | 0 | 0 |

The PE entrypoint row is the clearest defect: its declared range is only `[0x005394D4, 0x005394DE)`, but its CFG begins at `0x005392F4` and includes 133 instructions outside that range. The workflow's initial check only verified that the entrypoint address existed in the catalog; that was insufficient to establish a valid function body.

The disassembler intentionally records overlapping `alias` entries for shared epilogues, switch arms and exception funclets. Those are not automatically defects. The finding here is that out-of-range CFG data also appears in rows labelled `start`, including all three startup candidates.

## Engineering decision

1. Keep the recovered artifact as a candidate map and instruction-byte index only.
2. Do not use the raw catalog rows as a production function-dispatch manifest.
3. Before generating C, normalize each candidate to its declared `[address,end)` range and independently reconstruct its basic blocks from raw PE bytes.
4. Resolve overlapping `start` candidates and `alias` entries; retain alias dispatch only where a real branch target requires it.
5. Re-derive the entrypoint → CRT startup → WinMain chain from raw bytes and verify all direct and indirect control-flow edges.
6. Run the CPU-struct lifter only on bounded, reviewed functions; fail the batch on any unsupported instruction or generated `RECOMP_TODO`.

The new `tools/audit_pcrecomp_catalog.py` reproduces these structural metrics and is now part of the PCRecomp Actions workflow. The workflow uploads the quality report alongside the raw catalog.

## Scope

No generated C was compiled or executed by this audit. No function was registered in production dispatch. No original-game entrypoint, menu, map or gameplay was executed. No JTAG/GOD release gate is closed.
