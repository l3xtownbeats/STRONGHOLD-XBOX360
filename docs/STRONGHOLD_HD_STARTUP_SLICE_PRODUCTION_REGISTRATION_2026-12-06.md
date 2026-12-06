# Stronghold HD 1.11 — four-function startup slice (experimental; not in production XEX)

Date: 2026-12-06  
Exact PE32 SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
Generated C SHA-256: `8b95eb29ee3a81b7ec6aa8aedb703b27a56ebf23be7aedd1796748a34161f005`

## Current verified source state

The repository contains four generated PCRecomp functions and an atomic registration routine:

- Entry point: `0x005394D4`
- Security-cookie helper: `0x00548079`
- CRT startup: `0x005392F4`
- WinMain candidate: `0x00530960`

The registry implementation is `xbox360/stronghold_hd_startup_registry.c`; its host test verifies all four registrations, duplicate rejection, and rollback on a conflicting pre-existing address.

## Production build boundary

**These functions are not compiled into the standard production XEX.** The option `STRONGHOLD_ENABLE_EXPERIMENTAL_STARTUP_SLICE` defaults to `OFF`, and the standard Fast Track production configure command does not override it. Therefore the production `StrongholdHD.xex` does not contain this startup slice.

The earlier wording that said the functions were already compiled into the primary XEX was incorrect and is superseded by this correction.

## Experimental Xenon compile validation

The option is kept separate from the production build. Its ABI header is the pinned research header at `tools/experimental/pcrecomp_abi/recomp_pcrecomp_abi_guestmem.h`. CMake now checks that exact location and adds its directory only to targets built with the experimental option.

Fast Track now performs a second, isolated XSDK build with `STRONGHOLD_ENABLE_EXPERIMENTAL_STARTUP_SLICE=ON`; the generated experimental XEX is inspected for XEX2 magic and deleted immediately. This validates Xenon compilation only and does not replace or publish the production XEX. The CI run for this new step is pending at this checkpoint.

## Execution remains blocked

Even when the four-function slice is compiled and registered by `stronghold_pe32_bootstrap_load`, `execution_ready` deliberately remains false. The four functions are only the entry layer. The direct-call lower bound is 1,411 functions with 619 indirect CALL sites; the startup closure has unresolved Win32/audio/video imports and incomplete indirect-target attribution. Complete guest SEH search/unwind is also missing: `RaiseException` and `RtlUnwind` remain unbound.

No original `WinMain`, game menu, map, or gameplay execution is demonstrated. G4 remains OPEN; no gameplay or release gate is closed.
