# Stronghold HD 1.11 PCRecomp integration audit

Date: 2026-12-06

## Source identity and architecture

The pinned game image is the user's Stronghold HD 1.11 executable:
- PE32 / i386
- 2,787,616 bytes
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- Image base: `0x00400000`
- Entry VA: `0x005394D4` (RVA `0x001394D4`)
- `SizeOfImage=0x012AB000`
- Sections: `.text`, `.rdata`, `.data`, `.rsrc`
- Base relocation directory is absent and `IMAGE_FILE_RELOCS_STRIPPED` is set.

This is x86-32 code. XenonRecomp/UnleashedRecomp are PPC guest lifters and are not the correct translator for this executable. The selected x86-32 source is PCRecomp at pinned revision `904ac3129d0c9d05efbeec19a1dce6abbe7f5d26`.

## PCRecomp pipeline findings

The pinned PCRecomp tree exposes:
- `tools/pe/pe_analyze.py` for PE metadata and IAT map;
- `tools/disasm/disasm32.py` for Capstone-based recursive descent;
- `tools/lift/lift32_cpu.py` for x86-32 to C against an explicit CPU structure;
- `tools/lift/difftest.py` / Unicorn for instruction/function differential testing.

The generic `python -m tools <pe> --all` translator is not an acceptable production driver without additional guards. Its current `generate_recomp_files()` catches a lift exception and emits a placeholder function body marked `FAILED`, then still adds that function to the dispatch table. That violates this project's no-stubs rule and can produce a deceptively successful source-generation pass.

The production adapter must therefore use the CPU-struct lifter directly with an explicit, reviewed function catalog, fail the batch on any lift error or unsupported instruction, and emit a machine-readable manifest of:
- source PE SHA-256 and PCRecomp revision;
- function VA, byte range, instruction count and control-flow edges;
- lift status and unsupported instruction count;
- generated C SHA-256 per translation unit;
- differential-test status per function.

No function may be registered for dispatch unless its lift and differential test pass. Do not mark the PE entrypoint executable until the entire reachable startup chain, indirect targets, stack/SEH behavior, imports, and x87/SSE semantics have been covered.

## Import-count reconciliation

There are two different counts and they must not be conflated:
- The last XEX2 inspection reported **84 XEX imports** for the diagnostic Xenon executable.
- The original Stronghold HD PE32 image imports **185 symbols** (180 named + 5 ordinal) across 14 DLL descriptors.

The 84 XEX imports do not mean the original PE32 has only 84 Win32 imports. Current recorded runtime resolution is 123/185 names; this is static binding coverage, not semantic or dynamic-call validation.

## Current production target

The current `xbox360/CMakeLists.txt` already defines one production executable target named `StrongholdHD`, sets `OUTPUT_NAME "StrongholdHD"`, and passes it to `xsdk_add_xex` with the project Title ID. Its comment explicitly states that no alias/copy target exists. This corrects the stale claim that the current target still emits `StrongholdXbox360.xex` or duplicates `default.xex`.

The target still links a diagnostic `main.c`: it runs the native asset-probe path and does not invoke `stronghold_pe32_bootstrap_load()` or dispatch the original PE32 entrypoint. The bootstrap itself only becomes execution-ready after a translated function at the exact PE entry VA is registered. Thus the correct filename and successful XEX2 packaging do not imply original game execution.

## Next implementation gate

Build a project-owned fail-closed adapter around the pinned PCRecomp CPU-struct lifter. First generate and differentially verify a small, bounded startup function batch from the exact HD 1.11 image. Only then adapt the generated CPU ABI and guest-memory accesses to `StrongholdX86CpuState` / Xenon runtime, compile with the pinned XSDK, and register verified functions. No synthetic functions, generic success stubs, or untested import bindings.
