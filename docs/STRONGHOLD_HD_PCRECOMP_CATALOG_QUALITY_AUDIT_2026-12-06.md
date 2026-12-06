# Stronghold HD 1.11 PCRecomp catalog bounds audit

Date: 2026-12-06  
Source: exact HD 1.11 PE32 SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
PCRecomp: `sp00nznet/pcrecomp` revision `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26`  
CFG artifact: workflow run `47606372714`, artifact `15969636206`, ZIP SHA-256 `ef39509d2ee97cd3b438369d61d8539699d5081d75de132d4c9621be692cfb15`.

## Corrected result

**BOUNDS_CONSISTENT_START_EXTENTS**  
**LIFT STATUS: CATALOG_ONLY_REQUIRES_FAIL_CLOSED_LIFT_AND_DIFFERENTIAL_TESTS**

The first pass of this audit incorrectly treated every CFG block outside a row's declared `[address,end)` range as an invalid function boundary. That interpretation was wrong. PCRecomp's recursive descent follows direct branches and tail jumps, so a function's CFG intentionally includes reachable blocks outside its linear lift extent. The PE entrypoint's jump into CRT startup is a direct example. `clamp_extents()` separately bounds the byte range consumed by the lifter.

The correct structural checks are positive ranges, `size == end - address`, disjoint extents for rows marked `start`, and instruction-boundary evidence at each declared entry.

## Catalog totals

- Catalog rows: 7,434 (4,168 `start`, 3,266 `alias`).
- Recovered instructions: 2,059,552.
- Reported code-byte coverage: 1,330,779 / 1,380,352 (96.41%). This is a recovery metric, not semantic or runtime proof.
- All 4,168 `start` extents are positive.
- All 4,168 have `size == end - address`.
- No two `start` extents overlap.
- Every `start` row has an instruction record at its declared entry VA.
- CFG block sharing/overlap is expected for shared epilogues, tail jumps and aliases; it is not itself a function-boundary failure.

## Startup chain byte audit

| VA | Candidate | Kind | Declared bytes | CFG blocks | External CFG blocks | Bounded instructions | Bounded bytes | Byte gaps |
|---|---|---|---:|---:|---:|---:|---:|---:|
| `0x005394D4` | PE AddressOfEntryPoint | start | 10 | 28 | 27 | 2 | 10/10 | 0 |
| `0x005392F4` | CRT startup candidate | start | 397 | 27 | 3 | 127 | 397/397 | 0 |
| `0x00530960` | WinMain candidate | start | 2,032 | 83 | 5 | 487 | 2,032/2,032 | 0 |
| `0x00548079` | security-cookie startup candidate | start | 148 | 9 | 0 | 52 | 148/148 | 0 |

The PE entrypoint row is correctly bounded to 10 bytes: two instructions fully cover those bytes, including the call to the security-cookie helper and the tail jump to CRT startup. Its 27 external CFG blocks describe downstream control flow and are not bytes that the lifter reads as part of this 10-byte body.

## Engineering decision

1. Retain the raw catalog as the current function/alias candidate map.
2. Keep the new bounds audit in the PCRecomp Actions workflow so future source/tool changes cannot silently break start extents.
3. Before registering any translated function, run the CPU-struct lifter on an explicitly reviewed function and fail the batch on any exception or generated `RECOMP_TODO`.
4. Differentially test register/flag/guest-memory/stack effects against an independent x86 reference before dispatch registration.
5. Treat alias entries and indirect branch targets as a separate dispatch-closure problem; the current catalog does not prove all runtime indirect targets are covered.

## Scope

The PCRecomp CFG workflow succeeded and uploaded the candidate catalog. This audit validates the declared start extents and selected startup byte coverage only. No generated C was compiled or executed, no function was registered in production dispatch, and no original-game menu/gameplay or physical-console acceptance is claimed. JTAG/GOD release gates remain open.
