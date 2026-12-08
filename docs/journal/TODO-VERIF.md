# TODO-VERIF — OPEN / VERIFIED / REFUTED

## v0001 — OPEN — GATE-A on exact HEAD
- **Target:** integration/gamepad-native-v6, evaluated at f90df7c357a1d40c4cf729325267139fadfed2a3.
- **Method:** current Fast Track must complete GATE-A; verify host/static analysis and XEX2 build on the same SHA.
- **Current evidence:** run 47554655108 is PENDING with no jobs started. Older run 47553475802 belongs to a previous HEAD and failed its policy test.
- **Pass condition:** GATE-A SUCCESS on the exact final HEAD.

## v0002 — OPEN — Stronghold XEX2 artifact
- **Method:** list artifacts from the successful GATE-A run; download the artifact; confirm StrongholdHD.xex exists, is non-empty, is XEX2, and record byte count + SHA-256.
- **Pass condition:** same exact HEAD as v0001.

## v0003 — OPEN — Xenia Canary execution
- **Method:** confirm Xenia Canary downloads the exact v0002 artifact and uploads a runtime report with guest execution/log evidence.
- **Pass condition:** Xenia job SUCCESS on the same commit and exact XEX SHA. Download success alone is not a pass.

## v0004 — OPEN — release tags s1..s12
- **Method:** enumerate remote tag refs and compare names/targets against W01-W12 acceptance records.
- **Current evidence:** tag-list endpoint was not exposed by the connected GitHub tools in this session. No tag existence or target is inferred.
- **Pass condition:** authoritative tag/ref list reconciled.

## v0005 — OPEN — CI correction chain
- **Method:** verify the current-head Fast Track actually executes both the corrected uint16_t atlas source and policy-test initialization order.
- **Current evidence:** asset-stage run 47554655113 SUCCESS on HEAD f90df7c357a1d40c4cf729325267139fadfed2a3; Fast Track remains PENDING.
- **Pass condition:** GATE-A passes on exact current HEAD.


## v0006 — OPEN — Russian LOCALE_SNATIVELANGNAME policy alignment
- **Target:** tools/tests/test_workflow_policy.py and xbox360/tests/test_win32_hle_locale.c.
- **Finding:** The test queries LCID 0x0419 / LCType 0x0004 and compares the CP1251 fixture russian_native_language[]; the previous policy expected "Russian (Russia)".
- **Fix:** Commit accb44d2d18e5b38ee0597cafdb4879f270b8786 now checks for LOCALE_SNATIVELANGNAME and russian_native_language[].
- **Pass condition:** full Fast Track policy test and GATE-A succeed on the same exact HEAD. Asset-stage PASS alone does not close this item.


## v0007 — VERIFIED — RaiseException / RtlUnwind static IAT xrefs
- Input: Stronghold.exe, 2,787,616 bytes, SHA-256 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0.
- Method: tools/tests/stronghold_hd_import_xref.py with GNU objdump -p and objdump -d -Mintel; exact ImageBase + IAT RVA matching.
- Result: RaiseException IAT VA 0x0055211C has two direct indirect-call sites (0x00537031, 0x0054CB5A). RtlUnwind IAT VA 0x00552114 has one IAT tail-jump thunk at 0x0054E296 and three direct CALL sites (0x005371F5, 0x00541046, 0x00549C5B). The .text disassembly has 127 FS:[0] reference instructions.
- Regression: seven synthetic unit tests PASS locally; asset-stage run 47557289539 completed SUCCESS on exact HEAD f5d7cb10c289021ed54caa62b05721a9f01d084d and its log contains the xref-test invocation.
- Limit: static xrefs are not dynamic call frequencies and do not implement SEH. W02 import implementation remains OPEN pending W03.

## v0008 — OPEN — MSVC SEH registration record and handler formats
- Target: exact locked Stronghold HD executable.
- Method: inspect observed FS:[0] registration sites, handler entrypoints, scope-table metadata and unwind paths; validate recovered fields against concrete guest instruction accesses.
- Pass condition: field offsets, frame ownership, handler ABI and nested/unwind behavior are byte-verified and documented.

## v0009 — VERIFIED (main-thread base only) — Guest TIB / FS:[0] runtime ownership
- A bounded 4-KiB guest NT_TIB is reserved as GUEST_REGION_RUNTIME before PE mapping; CPU attachment installs fs_base.
- ExceptionList is initialized to 0xFFFFFFFF and Self to the TIB guest VA. StackBase/StackLimit remain zero until the guest scheduler owns a verified stack mapping.
- Checked FS-relative 8/16/32-bit reads/writes reject zero base, overflow and unmapped ranges with STATUS_ACCESS_VIOLATION.
- Asset-stage run 47558635581 SUCCESS on HEAD 0b54107977d9dbc4389765ddd7bf1c84458f499c; recomp_cpu, recomp_call, recomp_dispatch and win32_hle_runtime tests all PASS.
- Scope: one main guest thread only. Per-thread TIB isolation, exception-record/context dispatch, handler search and unwind are still OPEN; RaiseException/RtlUnwind remain unbound.

## v0010 — OPEN — GATE-A / XEX2 / Xenia on exact HEAD
- Target: current HEAD f5d7cb10c289021ed54caa62b05721a9f01d084d.
- Evidence: asset-stage PASS run 47557289539; Fast Track push run 47557289552 is PENDING with no jobs started at report time.
- Pass condition: GATE-A SUCCESS + non-empty StrongholdHD.xex XEX2 artifact + Xenia Canary execution of that exact artifact SHA.


## v0011 — OPEN — W01 current-head XEX2 / Xenia gate
- **Target HEAD:** b9a0ae0a5fd9662c6c53984b68f80006bc9c2ef4.
- **Asset regression:** PR asset-stage run 47557563422 completed SUCCESS on this exact HEAD; current W02 scanner test was already exercised in push asset-stage run 47557289539 on f5d7cb10c289021ed54caa62b05721a9f01d084d.
- **Fast Track:** push run 47557553569 is PENDING with no jobs started.
- **Pass condition:** GATE-A produces non-empty StrongholdHD.xex; record byte count/SHA-256; Xenia Canary executes that exact artifact.


## v0012 — OPEN — GDI32 registry-count policy correction
- **Target:** tools/tests/test_workflow_policy.py registry_entries matcher.
- **Finding:** the two Fast Track runs 47557289552 and 47557299677 failed at line 70 because the matcher omitted `gdi32`; actual registry rows and header constant are both 143.
- **Fix:** matcher now includes `gdi32`; no runtime table or HLE behavior changed.
- **Pass condition:** corrected-head Fast Track runs the complete policy test and GATE-A proceeds to XEX2.

## v0013 — OPEN — exact XEX artifact consumed by Xenia
- **Project decision:** d0001 requires Xenia to execute the same `StrongholdHD.xex` built by GATE-A and to report that file's SHA-256.
- **Observed workflow boundary:** the current Xenia profile job downloads the build artifact but runs `StrongholdXeniaProfile.xex`, a separate offscreen diagnostic target. This does not close the exact `StrongholdHD.xex` execution check.
- **Pass condition:** a Xenia report explicitly binds execution to the accepted `StrongholdHD.xex` hash, or d0001 is formally revised with a technically justified acceptance contract. Do not infer game execution from a profile-only pass.


## v0012 — VERIFIED — GDI32 registry-policy row count
- Matcher includes GDI32!GetDeviceCaps; registry/header cardinality = 143.
- The false-negative policy assertion is corrected; Fast Track re-run remains separate.

## v0013 — OPEN — exact Xenia artifact identity
- d0001 requires Xenia to execute the exact StrongholdHD.xex artifact from GATE-A and record its SHA-256.
- Current Xenia job uses StrongholdXeniaProfile.xex, a separate diagnostic target.
- Pass condition: report binds execution to accepted StrongholdHD.xex hash, or d0001 is formally revised with an evidence-backed contract.

## v0014 — OPEN — Fast Track v4 source-branch concurrency
- Group key migrates from v3/github.ref to v4/github.head_ref || github.ref_name.
- cancel-in-progress remains false.
- Pass condition: corrected v4 Fast Track starts GATE-A; push/PR events share the source branch key.

## v0015 — VERIFIED — guest-memory include for FS-relative CPU test
- test_recomp_cpu.c directly includes guest_memory.h; policy test pins this dependency.
- Asset-stage on the later corrected HEAD completed SUCCESS.

## v0016 — VERIFIED — NT_TIB runtime test arena capacity
- Test fixture now uses a 0x4000-byte guest arena for a 0x1000-byte NT_TIB.
- Policy test asserts the capacity. Asset-stage runs 47558628984 and 47558635581 both SUCCESS.

## v0017 — OPEN — W01 GATE-A / XEX2 / Xenia
- Pass condition: exact-head GATE-A SUCCESS, non-empty StrongholdHD.xex XEX2 with size and SHA-256, then Xenia execution of that same artifact SHA.


## v0018 — OPEN — W01 GATE-A on exact current HEAD
- **Target HEAD:** a4c57f05e5c93db6cd2dd4b89296380694409d1e.
- **Host evidence:** asset-stage run 47559199758 SUCCESS on this exact HEAD.
- **Fast Track:** PR run 47559199753 PENDING with no jobs at report time.
- **Pass condition:** Fast Track executes GATE-A on this HEAD and uploads a non-empty StrongholdHD.xex; record XEX2 magic, byte count and SHA-256.
 
## v0019 — OPEN — Xenia must execute the accepted StrongholdHD.xex
- The current workflow's Xenia profile job selects StrongholdXeniaProfile.xex, a separate offscreen diagnostic target.
- d0001 requires Xenia to execute the exact StrongholdHD.xex emitted by GATE-A and report its SHA-256.
- Pass condition: Xenia report binds execution to the accepted StrongholdHD.xex hash; a profile-only pass does not close this item.

## v0020 — OPEN — production XEX source integration boundary
- Current xbox360/CMakeLists.txt STRONGHOLD_SOURCES includes pe32_bootstrap.c but excludes the PE32 loader, x86 recomp CPU/call/dispatch, Win32 import binder/HLE and runtime modules.
- StrongholdHD.xex is presently copied from StrongholdXbox360.xex and is not the original Stronghold.exe guest executing through x86-to-PPC recompilation.
- Pass condition: production build includes a verified guest boot path and the same executable is run on Xenia/console. Until then, XEX2 build success is native diagnostic-shell evidence only.


## v0019 — OPEN — W01 v5 queue independence from K4
- **Finding:** workflow-level v4 concurrency remained held by the K4 diagnostic after GATE-A had failed, preventing the next source-branch Fast Track from starting.
- **Fix:** v5 concurrency key plus manual-only K4 diagnostic (workflow_dispatch.run_k4_diagnostic, default false); policy test pins both.
- **Pass condition:** new v5 push/PR Fast Track starts GATE-A without waiting for a K4 job; K4 remains manually runnable.

## v0018 — VERIFIED — W04 bounded x86 SEH registration-chain inspection
- `win32_seh.c` / `win32_seh.h` walk FS:[0] with bounded guest-memory reads and a 128-record maximum.
- Verified first two registration fields (Next, Handler) against locked-PE prologues at 0x00540F14 and 0x00549CAD; the handler-specific scope/cookie fields remain unresolved.
- Hostile-input test covers empty/two-frame chains, no partial writes on output-capacity failure, self/backward/cyclic links, unaligned/unmapped frames, unmapped handler, zero FS base, and maximum depth.
- Asset-stage run 47559470899 SUCCESS on HEAD 3133f93dca0b9512816410c6e7b82e47214d8dd6.
- Scope: inspection only. EXCEPTION_RECORD/CONTEXT, handler dispatch/search, MSVC scope tables and unwind are still OPEN; RaiseException/RtlUnwind remain unresolved.


## v0021 — OPEN — terrain-atlas Fast Track source matcher
- Fast Track run 47561213570 passed prior host binaries and failed policy line 490 because the matcher expected quote characters not present in the shell command.
- Matcher now checks actual unquoted source/test tokens.
- Pass condition: next GATE-A policy test completes and proceeds to XEX2.


## v0022 — OPEN — Asset-stage terrain-atlas matcher
- Align both asset_workflow source/test assertions with the unquoted GCC shell command. The next exact-head Fast Track must pass all policy checks.


## v0023 — OPEN — x87 Asset-stage policy token
- The Asset-stage path uses a quoted x87.c filter but its test source appears only unquoted in GCC shell.
- Policy matcher updated to reflect these actual forms.
- Pass: next exact-head Fast Track policy succeeds.


## v0024 — OPEN — audio leaf compile-command extraction
- The policy now selects the final occurrence of test_stronghold_hd_lift_00467F70.c before validating the Fast Track/Asset-stage compiler source list.
- This replaces first-occurrence split with rsplit; actual compiler commands are unchanged.
- Pass condition: next exact-head policy check passes and GATE-A proceeds to XEX2.


## v0025 — OPEN — Xenia profile find output escape
- Corrected the only remaining doubled backslash in fast-track.yml, in the profile HOME-file listing.
- The exact-XEX file listing already used one backslash; both find calls now share the valid GNU find newline form.
- Pass condition: exact-head Fast Track passes the global workflow escape assertion.


## v0027 — OPEN — tracked Xenon pcrecomp generated source
- GATE-A passed host tests/static analysis, then failed the generated Xenon lifter freshness check.
- Tracked output is synchronized to deterministic generator output; generator `--check` remains enabled.
- Pass condition: current-head generator `--check` and lifter `--selftest` pass, then continue to XSDK/XEX2.


## v0028 — OPEN — Xenon pcrecomp wr64 generator anchor
- Corrected the generator replacement literal to emit the closing quote in the generated wr64 Python f-string.
- Tracked generated output already contains the corrected spelling.
- Pass condition: exact-head `--check` plus lifter selftest pass; then XEX2 build can continue.


## v0029 — OPEN — MAP GM1 scene-store test token
- The policy now matches the unquoted /tmp/test_map_gm1_scene_store_fast spelling used by the actual workflow compile/run block.
- Pass condition: exact-head policy and GATE-A succeed, including the following Xenon lifter gates.


## v0030 — OPEN — Asset-stage MAP scene-store token
- Asset-stage policy matches the unquoted `/tmp/test_map_gm1_scene_store` binary path used in its GCC command and invocation.
- Pass condition: current-head workflow policy passes and GATE-A proceeds.


## v0031 — OPEN — Policy source-read ordering
- Move main_source and cmake_source reads to the top of test_workflow_policy.py before the scene-store checks that consume them.
- Retain the scene-store source/CMake assertions; remove later duplicate declarations.
- Pass condition: current-head GATE-A policy completes without NameError and advances to Xenon lifter checks.


## v0033 — OPEN — GATE-A pcrecomp Python dependency
- Include `tools/requirements-pcrecomp.txt` in the GATE-A sparse checkout and install it before the generated Xenon lifter selftest.
- The policy test checks both the sparse-checkout entry and install command.
- Pass condition: Capstone smoke import and lifter selftest pass, followed by XEX2 build.


## v0034 — OPEN — Xenon lifter x87 selftest byte operands
- The generator freshness check and Capstone import now pass; the selftest was supplying escaped text instead of actual x86 opcodes.
- Corrected the x87 bytes literals in both base and generated lifter selftest blocks to single Python hex escapes.
- Pass condition: selftest PASS on the exact generated source and continued GATE-A/XEX2 build.


## v0035 — OPEN — GATE-A checkout manifest index 4
- Checkout manifest checker found one mismatch: index 4 had stale paths and incorrect ordering versus current Fast Track GATE-A sparse-checkout.
- paths.yaml index 4 now mirrors the exact workflow list; other eight blocks matched.
- Pass condition: new host suite reports CHECKOUT_MANIFEST_PASS.


## v0036 — OPEN — W01 current-head XEX2 artifact and exact Xenia execution
- **Target HEAD:** pending commit correcting `paths.yaml` index 4 after base HEAD 3a0e038dd1292dd984eaa7d147e16a1d5327e5f1.
- **Observed:** Fast Track PR run 47569810579: Smoke PASS; GATE-A failed host tests at checkout manifest block 4; no XEX2 build or artifact; downstream exact-XEX Xenia job failed at artifact download.
- **Pass condition:** new exact-head Fast Track passes `CHECKOUT_MANIFEST_PASS`, host tests/static analysis, builds and uploads non-empty `StrongholdHD.xex` with XEX2 magic + size/SHA-256, then Xenia consumes the exact artifact and emits a report bound to that SHA.
- **Caveat:** the current XEX is a byte-identical native diagnostic alias, not yet the original Stronghold.exe guest executing through x86→PPC. Keep this distinction explicit.


## v0037 — OPEN — GATE-A host suite after GM1 fixture correction
- Checkout manifest index 4 now passes (`CHECKOUT_MANIFEST_PASS sparse_checkout_blocks=9 paths=49`) on HEAD 43b00a1e1dea3c2f1c38ebd54f60b277fd11209a.
- The next blocker is `test_asset_probe`: TYPE_MISC1 fixture had RGB555 values but asserted opaque ARGB1555 output.
- Fixture changed to opaque ARGB1555 red/green values 0xFC00 and 0x83E0.
- Pass condition: fresh exact-head GATE-A and Asset-stage both pass the GM1 fixture and continue through the complete host suite.


## v0038 — OPEN — GATE-A host suite after UTF-16LE policy matcher correction
- On HEAD b73c166315b2df636e21d5e3252cc392bec54ffc, checkout manifest PASS and all GM1/TGX/MAP host binaries passed; the GM1 TYPE_MISC1 fixture is now correct.
- The next failure was a brittle source assertion in `test_console_file_io.py` that expected the UTF-16LE high-byte expression on one line.
- Replaced with a whitespace-tolerant regex retaining the required cast/offset/shift semantics.
- Pass condition: fresh exact-head GATE-A passes full host suite, static analysis, and continues through XEX2 build/upload.


## v0040 — OPEN — verify UTF-16LE helper call-site assertion
- Current-head run 47571434190 passed the normalized high-byte expression check but failed the next assertion because the test omitted `(const char *)` from the actual `utf16_ascii_name` call.
- Updated the test to require the explicit cast used at the two call sites.
- Pass condition: fresh exact-head GATE-A passes the complete console file I/O source contract and host suite.


## v0041 — OPEN — stream-reader offset source contract
- Run 47571985725 failed only after earlier host tests passed; `test_stream_reader_contract.py` expected a `uint64_t byte_offset` variable.
- Actual source bounds `offset <= INT64_MAX` and passes a `LARGE_INTEGER` with `.QuadPart = (int64_t)offset` to `NtReadFile`.
- Test now asserts the real API type and conversion.
- Pass condition: fresh exact-head GATE-A passes this test, full host suite, static analysis and XEX2.

## v0042 — OPEN — verify source executable identity against source archive
- Library archive SHA-256: `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`.
- Extracted `Stronghold.exe` SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` (2,787,616 bytes); matches the current conversation file byte-for-byte.
- This resolves the archive-vs-executable digest distinction; it does not yet prove the PE is linked into the XEX runtime.


## v0044 — OPEN — strict XEX2 target-matrix compilation
- Run 47573881277 reached the real XEX2 build after Host tests, static analysis, R101, XSDK and SDL-xenon succeeded.
- Compile failed in shared main.c: platform path-size token was private to platform_file.c; K2 live-GM1 helper and normal-title GM1 audit were unused in other targets; preview-only target retained unused StrongholdMapWorld state.
- Scope each helper/state object to the build definitions that own its call sites, and publish the platform path capacity in platform_file.h.
- Pass condition: exact-head XEX2 matrix builds all targets, XEX2 inspection/retail-import checks pass, and R101 remains green.


## v0045 — OPEN — verify path capacities at their owning call sites
- HEAD f65a7f791e7f606a42df6f967cfce96e51fa04b5 had the 128-byte baked-atlas and 512-byte platform path capacities applied to the wrong main.c declarations.
- Restore STRONGHOLD_BAKED_ATLAS_PATH_BYTES in load_baked_tile_atlas_page and use STRONGHOLD_PLATFORM_PATH_BYTES in audit_runtime_gm1_registry.
- Strengthen policy checks to inspect each function body separately.
- Pass condition: fresh exact-head Host tests and complete strict XEX2 matrix pass.


## v0047 — OPEN — validate primary StrongholdHD target naming through policy and CI
- CMake primary target is now StrongholdHD, and the target directly emits StrongholdHD.xex; the old target alias/self-copy no longer exists.
- Update the workflow policy test's target extraction and XSDK compile-definition expectation to StrongholdHD.
- Keep StrongholdXbox360.log as a runtime log filename; it is separate from the XEX target.
- Pass condition: exact-head Host tests, XEX2 import inspection and exact-artifact Xenia all pass.


## v0048 — OPEN — single-XEX manual build policy
- Fast Track run 47575620337 on HEAD e7abfbddc94c82e24078c794aeb63f5555995703 failed Host tests in test_manual_build_workflow.py: the test still required StrongholdXbox360.xex and default.xex.
- Manual workflow now builds, inspects, safety-scans and packages one StrongholdHD.xex.
- Update the test to require the StrongholdHD scan, import inspection, Aurora copy and SHA-256; reject obsolete XEX names.
- Pass condition: exact-head Host suite and subsequent XEX2/Xenia checks pass.


## v0049 — OPEN — W01 exact-head GATE-A retry after cancelled run
- Target base HEAD: `bc5a7c30888c9afe41a17d5afb442d93b902bc09` on `integration/gamepad-native-v6`.
- Fast Track run 47576834571 is cancelled and GitHub reports zero jobs; it supplies no GATE-A, XEX2 artifact, or Xenia evidence.
- A journal-only commit is being pushed to trigger a fresh exact-head Fast Track run.
- Pass condition: exact-head GATE-A completes Host/static/R101 and the XEX2 build/inspection/upload; Xenia consumes that exact artifact and reports its SHA-256.
- Caveat: current CMake still excludes PE32 loader/recompiler/HLE from the production XEX. A diagnostic StrongholdHD.xex is not acceptance of original Stronghold.exe guest execution.


## v0050 — OPEN — exact HD file-read/seek wrapper slice
- HEAD under test: c645a81bf1a61efb0b81a350fc04a6e248003034 on integration/gamepad-native-v6.
- Implemented: host-tested exact-address lifts 0x00535F06, 0x005425D3, and 0x005428A0; added cdecl/critical-section, handle lookup, SetFilePointer and high-DWORD regression cases.
- Evidence: Native asset/TGX run 47578330692 completed SUCCESS; host log reports stronghold_hd_resource_lifts: PASS.
- Next gate: lift the real inner reader 0x00535945 (ReadFile, text/binary handling, CR/LF, seeking and error paths); the test-only callee used for 0x00535F06 is not production behavior.
- Boundary: current CMake still excludes these experimental lifts from production StrongholdHD.xex; no original PE execution, exact-head XEX2 artifact, Xenia run or console acceptance is implied. Keep W01 and the release lock OPEN.


## v0051 — OPEN — W01 Fast Track scheduling on current branch HEAD
- Branch HEAD checked: `0571efc9ec4dc87ea76c32c411ec56d9ac2c015b`.
- Fast Track PR run 47578843793 is pending but has zero jobs; push run 47578837722 is cancelled. Combined commit status has no contexts, and the PR run has no artifacts.
- No exact-head GATE-A result, StrongholdHD.xex XEX2 artifact, or exact-artifact Xenia report exists.
- Pass condition: a new Fast Track run for the current descendant starts GATE-A, passes Host/static/R101, builds and inspects a non-empty XEX2, uploads StrongholdHD.xex with SHA-256, and Xenia consumes that exact artifact and reports the same hash.
- Caveat: XEX2/Xenia diagnostic acceptance is distinct from original Stronghold.exe guest execution; production PE32/recompiler/HLE linkage remains an independent architectural blocker.


## v0052 — OPEN — W01 XSDK scalar file ABI and XEX2 rebuild
- **Failure evidence:** Fast Track PR run 47579236857 on predecessor HEAD 7603cda3ee2c048dbd644ad66ab25f67e6b077ce passed Host/static/R101 and XSDK setup, then failed the production XEX build in xbox360/platform_file.c because of LARGE_INTEGER/QuadPart mismatches and uint32 size_t type-limits.
- **Current HEAD:** 4dbf3e2746acef040d8a7424ae56852da60c08a restored the Win32 LARGE_INTEGER fake shim, which does not match the pinned XSDK ABI. Its Native asset/TGX run passed, but the Fast Track push run was cancelled.
- **Correction:** adapter and fake header/mocks now use uint64_t metadata and const uint64_t * byte offsets; high-offset rejection regressions and ABI contract assertions added.
- **Pass condition:** fresh exact-current-HEAD Fast Track passes Host/static/R101, builds a non-empty StrongholdHD.xex with XEX2 inspection and SHA-256, and Xenia scans and executes that same artifact.
- **Do not infer:** previous Xenia job did not execute Xenia; its malware scan failed because the build artifact contained no StrongholdHD.xex.

## v0053 — VERIFIED — W05 exact Stronghold handler/scope-table static audit
- Locked input Stronghold.exe is 2,787,616 bytes with SHA-256 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0.
- tools/tests/stronghold_hd_seh_semantics.py checks the .rdata RaiseException template at VA 0x0055C314 and 100 exact instruction sites, including both RaiseException paths, handlers 0x00540FA4/0x00549C68, two distinct 12-byte scope-table layouts (bias 0x10 vs 0), callback trampoline and all three RtlUnwind sites.
- Synthetic tests reject mutated template, handler/scope instructions, RtlUnwind target and out-of-raw-section PE RVA reads.
- CI asset-stage run 47966433016 SUCCESS on code/policy HEAD f87b83f7d6c6ef1a3d7819f0263b29584e11d89a; the log runs test_stronghold_hd_seh_semantics.py.
- Scope is static reverse-engineering evidence only. No handler dispatch, exception/context construction or unwind is implemented. RaiseException/RtlUnwind remain unresolved.
- **Next v0054 / W06:** recover the complete dispatcher frame and registration-layout ABI; create guest handler invocation/search and a separate unwind restoration layer with nested-frame and continuation-IP tests before binding either import.


## v0054 — OPEN — seed the verified compiler-generated SEH handler into the original PE closure
- **Exact source:** Stronghold.exe, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- **Failure evidence:** main-branch full-closure run 47964472808 lifted 1,771 functions with zero TODO/exception, compiled the closure for Xenon PPC and linked an isolated XEX; Xenia stopped at guest VA `0x0053F3E0` after 557 dispatches.
- **Root evidence:** PE VA `0x0053F384` pushes `0x0053F3E0` then `FS:[0]`; VA `0x0053F3C2` installs the new FS head. The handler is a catalog start (171 bytes, 27 blocks) but was not in the 1,771 lifted closure.
- **Fix under verification:** branch `work/stronghold-seh-root-20261208`, HEAD `23196bc75d21b6c4e92f49d294e609984416c32f`; exact PE-byte test added and `0x0053F3E0` added to `seh_handler_seeds`. Local byte test PASS.
- **Current run:** 48071698025 was IN_PROGRESS at 2026-12-08T18:35:11+05:00.
- **Pass condition:** CI verifies the exact registration bytes, the closure includes `0x0053F3E0` in the zero-TODO safe set, Xenon PPC compile/link pass, and Xenia advances past this handler. If a new guest VA faults, classify it from exact PE/SEH registration evidence and repeat; do not mark SEH complete after one root.
- **Boundary:** handler-root inclusion is not a complete SEH implementation. Exception search, dispatcher ABI, context construction, unwind and continuation semantics remain independently open.

## v0055 — OPEN — restore measurable offscreen Xenia frame telemetry on integration branch
- **HEAD:** `adb4d3a7f987126e6ec78b73489b31fbc62bdcab` on `integration/gamepad-native-v6`.
- **Run:** Fast Track 48070424817. Host smoke and GATE-A/XEX2 build passed; exact-XEX guest-log identity verifier passed for the 811,008-byte XEX (SHA-256 `1137e7ee039d4cbcb7fd9399114940271ee24e1ea9b6b05fa4e9f330d3fb37df`).
- **Failure:** the separate offscreen profile job found zero `PERF_FRAME_WINDOW` records; the profile requires at least three. This is a telemetry/profile failure, not a GATE-A compile failure.
- **Pass condition:** run the exact built XEX through the offscreen Xenia profile and produce at least three valid frame-window samples with required FPS/freeze thresholds. Keep the profile result distinct from original Stronghold PE guest execution and physical-console gameplay.


## v0056 — OPEN — audit runtime frame ABI for PE handler 0x0053F3E0
- Run 48071698025, branch `work/stronghold-seh-root-20261208`, HEAD `23196bc75d21b6c4e92f49d294e609984416c32f`.
- Exact PE registration test PASS; 1,773 functions registered; zero-TODO closure gate, host compile, Xenon PPC compile and isolated XEX link PASS.
- Xenia still reports `EIP=0x0053F3E0`, `EXCEPTION_ACCESS_VIOLATION`. The register context changed after seeding, but function inclusion alone did not resolve execution.
- Observed mismatch: FS head `0x030FFB48`, stack `0x03000000..0x03100000`, but handler's second argument in EBX is `0x0063ECC8`, outside the stack. The SEH dispatcher has no PE-specific frame-range record for this handler and may use a synthetic fallback.
- Pass condition: prove registration record and EstablisherFrame layout from exact PE instructions; correct dispatcher ABI/frame handling; add regression test; Xenia advances past `0x0053F3E0`. Do not guess offsets.

## v0057 — VERIFIED — Xenia profile parser correction on exact predecessor HEAD
- Integration HEAD `b36762f83ba7ab8e261f27a378ab0bfd662c43d7`.
- Parser accepts optional p95/p99 fields; tests cover percentile-bearing and legacy records.
- Prior real profile artifact contains 17 windows, zero >50 ms freezes; local regex matched all 17.
- Fast Track 48072175614 completed SUCCESS on exact HEAD `b36762f83ba7ab8e261f27a378ab0bfd662c43d7`: SMOKE FIRST, GATE-A BUILD and XENIA Canary all SUCCESS.
- The Xenia artifact verifies the exact 811,008-byte StrongholdHD.xex SHA-256 `1137e7ee039d4cbcb7fd9399114940271ee24e1ea9b6b05fa4e9f330d3fb37df`, TITLE_START marker and profile output. The report explicitly says gameplay_claim=false; no gameplay or console FPS acceptance follows.


## v0058 — VERIFIED — Sourcehold upstream static porting assessment
- Audited upstream master HEAD `779cc325103148eb85f1ae16790c196d50d5059e` (2024-07-08), GitHub-reported MIT license, recursive tree and core parser/game/render/input/build sources.
- Useful references: TGX RLE, GM1 seven-type/tile atlas, PKWARE map preview, MLB strings and GUI resource indices.
- Confirmed incomplete state: preview-only map parser, CRC stub, randomized map terrain, debug-only World, Building stubs, empty ECS manager, skipped ANI chunks and incomplete GUI/campaign.
- Confirmed platform mismatch: SDL2/OpenAL/FFmpeg/EnTT host/mobile design; no Xenon/XDK/xSDK/XEX path.
- Report: `docs/research/sourcehold_porting_assessment.md`.
- Research only; no code imported and no Stronghold gate closed. Follow-up: bounded TGX/GM1 differential tests against locked Xbox-target assets.


## v0059 — OPEN — exact-current-HEAD Fast Track after Sourcehold research journal
- Current branch `integration/gamepad-native-v6`, HEAD `b1234af981da0cb616ed19797e6135a3d2b958b4`.
- New Fast Track run `48074691509` was PENDING with no jobs at last poll.
- Prior run `48073290025` on predecessor HEAD `6afc72049a08871d8f20d6d4419f6a3381bcfee6` was still in progress: SMOKE FIRST PASS; GATE-A host tests/static/R101 PASS and XSDK dependency installation active.
- Pass condition: current-head run completes SMOKE, GATE-A/XEX2, exact-XEX Xenia marker/profile and release-lock checks. Even then, gameplay_claim remains separate and open.


## v0060 — OPEN — current-head Fast Track after SEH contract report
- Current integration HEAD at record time: `9ee0188fb96b19943b5b187434e9d96eeca84dae`; run `48076241226` PENDING.
- Predecessor run `48073290025` at `6afc72049a08871d8f20d6d4419f6a3381bcfee6` completed SUCCESS for SMOKE, GATE-A, PREP-RELEASE, XENIA Canary and RELEASE-LOCK. GATE-B/G3/K4 and milestone contour skipped; publish skipped.
- Exact XEX: 811,008 bytes, SHA-256 `1137e7ee039d4cbcb7fd9399114940271ee24e1ea9b6b05fa4e9f330d3fb37df`.
- Exact Xenia marker is TITLE_START only (`gameplay_claim=false`). Profile is generated checkerboard fixture, assets/Mission 1/Russian runtime unavailable, GPU fence pending. No game/console performance acceptance.
- Run `48074981817` on prior HEAD `054f290...` had SMOKE/GATE-A/PREP-RELEASE PASS, XENIA and RELEASE-LOCK still active at last poll.
