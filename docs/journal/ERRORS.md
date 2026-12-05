# ERRORS — append-only

## e0001 — 2026-12-05 — GATE-A policy test NameError
- **Symptom:** Fast Track run 47553475802 on HEAD 0e71b9ae40ed6b5feca833cdec8b6f3d6731ee12 failed at tools/tests/test_workflow_policy.py:226 with NameError: header_source.
- **Cause:** A stale policy assertion referenced a variable removed by an earlier refactor.
- **Fix:** Commit a4df69583eb73e7212653d1c519f0eae3e32f1f2 replaced it with a direct read of xbox360/win32_hle.h.
- **Regression:** OPEN — current-head GATE-A must pass; older failure is not a current-head regression result.
- **Lesson:** Policy scripts must be run in the same sparse checkout as the workflow.

## e0002 — 2026-12-05 — GM1 atlas type-limits warning
- **Symptom:** asset-stage run 47554540235 on HEAD 69797c417cb32f4943a9b2cb7c2b9ba3c5d62bfb failed at xbox360/map_gm1_terrain_atlas.c:106 under -Werror=type-limits.
- **Cause:** descriptor.global_last is uint16_t, so comparison against UINT32_MAX is statically unreachable.
- **Fix:** Commit 2358860328bb4324e44f2c4aaff843325bc3cc6c6 removed the impossible comparison. The uint16_t value promotes safely for global_last + 1u.
- **Regression:** asset-stage run 47554655113 completed SUCCESS on descendant HEAD f90df7c357a1d40c4cf729325267139fadfed2a3.
- **Lesson:** bounds checks must match the declared field width; avoid impossible comparisons under strict compiler warnings.

## e0003 — 2026-12-05 — policy test source initialization order
- **Symptom:** policy script used platform_file_source before assignment at the source check around lines 266-268.
- **Cause:** an assertion was placed before the read_text initialization of the source variable.
- **Fix:** commit f90df7c357a1d40c4cf729325267139fadfed2a3 moved initialization above the first use.
- **Regression:** OPEN — current-head Fast Track/GATE-A has not yet run; asset-stage alone does not execute all Fast Track policy checks.
- **Lesson:** policy tests must initialize source text before every assertion that reads it.


## e0004 — 2026-12-05 — stale GetLocaleInfoA policy expectation
- **Symptom:** Fast Track run 47554655108 on HEAD f90df7c357a1d40c4cf729325267139fadfed2a3 failed at tools/tests/test_workflow_policy.py:229 because the policy required the literal English label "Russian (Russia)" in test_win32_hle_locale.c.
- **Cause:** The regression test queries LCID 0x0419 with LCType 0x0004 (LOCALE_SNATIVELANGNAME) and verifies the CP1251 bytes of the native language name "русский". This API constant returns the native language name, not an English locale display label.
- **Fix:** Commit accb44d2d18e5b38ee0597cafdb4879f270b8786 changed the policy assertion to require the LOCALE_SNATIVELANGNAME marker and the russian_native_language[] fixture; the runtime HLE and byte-exact test were left unchanged.
- **Regression:** Native asset/TGX run 47555094635 completed SUCCESS on HEAD accb44d2d18e5b38ee0597cafdb4879f270b8786. Full Fast Track/GATE-A is still OPEN.
- **Lesson:** Policy expectations must match the specific Win32 LCTYPE, not a different English display-name field.


## e0005 — 2026-12-05 — GetDeviceCaps TECHNOLOGY capability index
- Symptom: asset-stage on intermediate HEAD e39e7f0b2e73ec413d93e2b068bfc80def1e578f failed in test_user32_hle.c:165 because GetDeviceCaps output did not match the capability-index fixture.
- Cause: the implementation used index 1 (DT_RASDISPLAY) where the regression expected the distinct TECHNOLOGY capability at index 2.
- Fix: commit 6f1e31186308ea29928013bd8851916b0a0c938b changed the switch constant to GDI32_TECHNOLOGY = 2. The following asset-stage run 47557209693 on descendant HEAD 2d5261d72feda1b9c539ae7b6580f2b7097e688c passed; run 47557289539 on f5d7cb10c289021ed54caa62b05721a9f01d084d also passed.
- Regression: PASS on the two descendant runs above.
- Lesson: do not use adjacent GetDeviceCaps indices interchangeably.

## e0006 — 2026-12-05 — W02 SEH IAT audit implementation boundary
- Symptom: the HD executable imports RaiseException and RtlUnwind but the current HLE registry does not register either API.
- Cause: runtime attach does not yet initialize the guest TIB/FS:[0] registration chain, and the dispatch table does not contain the original verified exception-handler bodies.
- Fix in this package: add static IAT xref discovery, exact-input hashing, report and synthetic tests. No API success stub was added.
- Regression: seven local synthetic tests PASS; asset-stage run 47557289539 PASS on exact package HEAD f5d7cb10c289021ed54caa62b05721a9f01d084d.
- Lesson: import discovery is not semantic implementation; SEH must be built as a coherent runtime subsystem.


## e0007 — 2026-12-06 — GATE-A registry-count policy false negative
- **Symptom:** Fast Track push run 47557289552 and PR run 47557299677 both failed at tools/tests/test_workflow_policy.py:70.
- **Cause:** the registry-row matcher included Kernel32, User32 and DirectDraw handler namespaces but omitted GDI32. Actual registry rows = 143; header constant = 143; policy matcher count = 142. The missing entry is GDI32!GetDeviceCaps.
- **Fix:** include `gdi32` in the matcher. This changes only the test's namespace enumeration; HLE registry/runtime code is untouched.
- **Regression:** OPEN until corrected-head Fast Track passes the exact policy script and reaches GATE-A XEX2 upload.
- **Lesson:** policy assertions must enumerate every module family represented in the production export table.


## e0007 — 2026-12-06 — GDI32 export policy false negative
- **Symptom:** Fast Track runs 47557289552 and 47557299677 failed at tools/tests/test_workflow_policy.py:70.
- **Cause:** source matcher omitted the GDI32 handler namespace; the registry/header both contain 143 entries but matcher counted 142. Omitted row: GDI32!GetDeviceCaps.
- **Fix:** include gdi32; runtime registry unchanged.

## e0008 — 2026-12-06 — Fast Track v3 queue split
- **Symptom:** current-head Fast Track runs stayed pending with zero jobs while K4 jobs held old v3 concurrency.
- **Cause:** workflow group used github.ref, distinguishing refs/heads and refs/pull/.../merge for the same source branch.
- **Fix:** v4 group key uses github.head_ref || github.ref_name; cancellation remains false.
- **Regression:** verify v4 group starts GATE-A and shares one source-branch queue.

## e0009 — 2026-12-06 — FS-relative guest-memory test compile dependency
- **Symptom:** asset-stage run 47558191816 failed because test_recomp_cpu.c instantiated StrongholdGuestMemory while recomp_cpu.h only forward-declares it.
- **Fix:** direct guest_memory.h include and policy assertion. The current-head asset-stage passed after this correction.

## e0010 — 2026-12-06 — NT_TIB test arena undersized
- **Symptom:** asset-stage run 47558519056 failed at test_win32_hle_runtime.c:600 because attach_cpu could not allocate a 0x1000-byte TIB in a 128-byte arena.
- **Fix:** increase only the test arena to 0x4000 bytes and assert this capacity in policy. No runtime semantics were weakened.
- **Regression:** current-head asset-stage push 47558628984 and PR 47558635581 both SUCCESS.


## e0011 — 2026-12-06 — Fast Track flags-test policy regex
- **Symptom:** Fast Track run 47558793386 on HEAD 3bdcd0b350bc9ea57bc537c3e5f236a922c58761 failed at tools/tests/test_workflow_policy.py:57 before the XSDK/XEX2 build.
- **Cause:** the policy regex expected whitespace between recomp_cpu.c and test_recomp_flags.c, but the workflow uses a literal shell line-continuation backslash between those tokens.
- **Fix:** commit d4280ee07ccc292c4a509fb3b0e2c98d7558699a updates the regex to accept the backslash plus newline/indentation. The corrected regex was checked against the actual workflow text.
- **Regression:** Native asset/TGX run 47559199758 completed SUCCESS on exact HEAD a4c57f05e5c93db6cd2dd4b89296380694409d1e. Fast Track remains pending; this does not prove XEX2.
- **Lesson:** policy tests parsing YAML shell commands must model escaped line continuations, not only plain whitespace.


## e0012 — 2026-12-06 — Optional K4 compiler held the W01 workflow lock
- **Symptom:** corrected source branch Fast Track stayed PENDING with no jobs while an earlier Fast Track run continued its K4 XSDK compiler build after GATE-A had failed.
- **Cause:** source-branch concurrency was set at workflow scope, so the unrelated 60-minute K4 diagnostic held the same v4 lock as required W01 builds.
- **Fix:** migrate to v5 source-branch key and make K4 run only on manual workflow_dispatch when run_k4_diagnostic=true (default false). Required push/PR W01 runs skip K4.
- **Safety:** preserve cancel-in-progress=false and do not cancel existing evidence jobs.
- **Regression:** OPEN until the v5 run begins GATE-A and reaches a terminal result.


## e0013 — 2026-12-06 — Terrain-atlas workflow matcher assumed YAML quotes
- **Symptom:** Fast Track run 47561213570 failed in tools/tests/test_workflow_policy.py:490.
- **Cause:** policy required quoted source/test path strings, while the actual GCC shell command contains unquoted `xbox360/map_gm1_terrain_atlas.c` and `xbox360/tests/test_map_gm1_terrain_atlas.c`. Both files are present and the test is compiled/run.
- **Fix:** match the real unquoted tokens; no workflow command or runtime code changes.
- **Regression:** OPEN until corrected-head policy and GATE-A pass.


## e0014 — 2026-12-06 — Asset-stage terrain-atlas matcher also expected quotes
- **Cause:** after Fast Track assertion correction, two adjacent policy checks still required quoted terrain-atlas source/test tokens in asset_workflow. The actual Asset-stage GCC command uses the same paths unquoted.
- **Fix:** change the two assertions to match their actual unquoted spelling. The command remains unchanged.
- **Regression:** OPEN until current-head Fast Track passes the policy script.


## e0015 — 2026-12-06 — x87 Asset-stage path matcher assumed quotes
- **Symptom:** Fast Track run 47561677569 failed at tools/tests/test_workflow_policy.py:511 after prior test binaries passed.
- **Cause:** x87.c appears quoted in Asset-stage path filters; tests/test_x87.c is only present as an unquoted compile operand.
- **Fix:** match x87 test source unquoted in asset_workflow, preserving the quoted x87.c path assertion.
- **Regression:** OPEN until exact-head policy and GATE-A pass.


## e0016 — 2026-12-06 — Audio-leaf policy sliced path-filter occurrence
- **Symptom:** Fast Track run 47562064283 failed at tools/tests/test_workflow_policy.py:584.
- **Cause:** the filename test_stronghold_hd_lift_00467F70.c first occurs in the workflow path list and later in the GCC command. split(..., 1) selected the first occurrence, so the counted source list was not the audio build command.
- **Fix:** use rsplit(..., 1) for both Fast Track and Asset-stage extraction; the last occurrence anchors the source window to the GCC operand.
- **Regression:** OPEN until exact-head policy and GATE-A pass.


## e0017 — 2026-12-06 — Doubled backslash in Xenia profile find format
- **Symptom:** Fast Track run 47562699889 failed at policy line 449.
- **Cause:** Xenia profile file listing contained a doubled backslash in GNU find `-printf '%p %s bytes\\n'`.
- **Fix:** use one `\n` escape; this produces a line break and satisfies the workflow escape policy.
- **Regression:** OPEN until corrected-head GATE-A passes.


## e0019 — 2026-12-06 — Stale tracked Xenon pcrecomp lifter
- **Symptom:** GATE-A run 47564006591 failed at `python3 tools/patch_pcrecomp_lifter_for_xenon.py --check` with `Xenon lifter is stale`.
- **Cause:** tracked `lift32_cpu_xenon.py` contained one redundant manually-added x87 fallback `RECOMP_TODO` line absent from deterministic generator output.
- **Fix:** regenerated the tracked output from the committed generator and vendored source. No generator patch or base-source changes.
- **Regression:** OPEN until exact-head freshness check and Xenon lifter `--selftest` pass.


## e0020 — 2026-12-06 — Xenon lifter generator dropped wr64 closing quote
- **Symptom:** regenerated Xenon lifter and source patch disagreed in the non-XMM `wr64` emission.
- **Cause:** the new replacement literal in tools/patch_pcrecomp_lifter_for_xenon.py ended after the comma and omitted the generated f-string's closing double quote.
- **Fix:** append the missing quote to the replacement value so deterministic output matches the tracked lift32_cpu_xenon.py.
- **Regression:** OPEN until generator freshness and Xenon lifter selftest pass in GATE-A.


## e0021 — 2026-12-06 — MAP scene-store temporary binary policy quoting mismatch
- **Symptom:** Fast Track run 47565610767 failed at tools/tests/test_workflow_policy.py:494.
- **Cause:** fast-track.yml names and executes `/tmp/test_map_gm1_scene_store_fast` without quotes, but the policy searched for a quoted spelling.
- **Fix:** update the policy to match the actual unquoted shell token. No build or runtime source changed.
- **Regression:** OPEN until the next exact-head Fast Track passes the assertion.


## e0022 — 2026-12-06 — Asset-stage scene-store temporary binary matcher
- **Symptom:** after the Fast Track scene-store token was fixed, static inspection found the corresponding Asset-stage assertion still expected quote characters.
- **Cause:** asset-staging-tests.yml compiles and runs `/tmp/test_map_gm1_scene_store` unquoted.
- **Fix:** match that unquoted shell token. No runtime or build implementation changed.
- **Regression:** OPEN until exact-head policy and GATE-A pass.


## e0023 — 2026-12-06 — Workflow policy used source text before assignment
- **Symptom:** Fast Track run 47566522601 failed at line 499 with NameError: cmake_source is not defined.
- **Cause:** scene-store policy checks appeared earlier than the later main_source/cmake_source assignments.
- **Fix:** move both file reads to the initial top-level setup; remove the later duplicate reads. No project CMake or runtime source changed.
- **Regression:** OPEN until the next exact-head policy and GATE-A pass.


## e0025 — 2026-12-06 — Capstone omitted from GATE-A sparse checkout/dependency install
- **Symptom:** GATE-A run 47567025150 failed lifter selftest with `ModuleNotFoundError: No module named 'capstone'` after generator freshness passed.
- **Cause:** requirements-pcrecomp.txt already declares Capstone, but GATE-A neither checked out that file nor installed it before selftest.
- **Fix:** add the requirements file to sparse-checkout, install it before lifter verification, and smoke-import Capstone.
- **Regression:** OPEN until the current-head GATE-A selftest passes.


## e0026 — 2026-12-06 — x87 selftest passed literal escape text instead of opcode bytes
- **Symptom:** GATE-A on HEAD f98ff527 failed the Xenon lifter selftest at the first fld1 expectation despite correct dispatch code and available Capstone.
- **Cause:** the Python bytes literals used two backslashes before each x86 hex byte (for example `b"\\\\xd9\\\\xe8"`), so they encoded printable escape text rather than bytes D9 E8.
- **Fix:** change the test literals to single Python hex escapes in both vendored base and generated Xenon selftest.
- **Regression:** OPEN until selftest confirms fld1/fldz/fchs/x87 memory and status paths, and GATE-A reaches XEX2.


## e0027 — 2026-12-06 — GATE-A sparse-checkout manifest drift
- **Symptom:** host-test step in run 47568474457 failed with `CHECKOUT_MANIFEST_FAIL expected_blocks=9 actual_blocks=9`.
- **Cause:** paths.yaml checkout index 4 retained three source paths no longer present in GATE-A sparse-checkout and had `third_party/pcrecomp` ordered differently. All other eight checkout blocks matched exactly.
- **Fix:** synchronize index 4 with the current 14-entry Fast Track block. Index 5 already matches the new exact-XEX Xenia verifier checkout.
- **Regression:** OPEN until the manifest checker passes on current HEAD.


## e0028 — 2026-12-06 — GATE-A checkout manifest omitted current PE32 tools
- **Symptom:** Fast Track run 47569810579 failed host tests with `CHECKOUT_MANIFEST_FAIL`; block 4 differed while the other eight checkout blocks matched.
- **Cause:** `paths.yaml` index 4 had 14 stale entries and omitted three current workflow paths: `tools/stronghold_hd_pe32_inventory.py`, `tools/stronghold_hd_recomp_prepare.py`, and `tools/patch_pcrecomp_lifter_for_xenon.py`.
- **Fix:** update index 4 to the exact 17-entry sparse-checkout list and preserve workflow order. No runtime source/build command changed.
- **Regression:** OPEN until fresh exact-head GATE-A reports `CHECKOUT_MANIFEST_PASS` and continues to XEX2.
- **Lesson:** sparse-checkout manifest must track every explicit top-level PE32/recompiler tool as well as directory roots.


## e0029 — 2026-12-06 — GM1 TYPE_MISC1 fixture omitted ARGB1555 alpha
- **Symptom:** Fast Track run 47570480362 passed the checkout manifest, then failed `test_asset_probe` with the generic GM1 interface/animation/RGB555/bounds validation message.
- **Cause:** TYPE_MISC1 decoder correctly reads ARGB1555 alpha from bit 15. The fixture used little-endian `0x7C00`/`0x03E0` but expected opaque red/green pixels.
- **Fix:** change fixture words to `0xFC00`/`0x83E0`, preserving the intended opaque ARGB1555 test. No production decoder change.
- **Regression:** OPEN until fresh host CI passes `test_asset_probe` and GATE-A continues to XEX2.
- **Lesson:** fixture alpha bits must match the declared ARGB1555 pixel format; RGB555 test literals are not interchangeable.


## e0030 — 2026-12-06 — UTF-16LE source assertion depended on formatting
- **Symptom:** Fast Track run 47570866404 passed the checkout manifest and all earlier host binaries, including `test_asset_probe`, then failed `tools/tests/test_console_file_io.py:19` with AssertionError.
- **Cause:** the test required `const uint16_t high = ...` as one literal line, while `platform_file.c` expresses the same safe extraction over two lines.
- **Fix:** replace the brittle literal substring with a whitespace-tolerant regex preserving the exact casts, `byte_offset + 1u`, and `<< 8` semantics.
- **Regression:** OPEN until the exact-head host suite passes the source-contract test and continues to XEX2.
- **Lesson:** source-contract tests should pin semantic token order, not clang-format line wrapping.


## e0032 — 2026-12-06 — UTF-16LE helper call assertion omitted required cast
- **Symptom:** Fast Track run 47571434190 passed the whitespace-tolerant high-byte extraction check, then failed `test_console_file_io.py:24`.
- **Cause:** the helper accepts `const char *`, while `FILE_DIRECTORY_INFORMATION.file_name` is a UTF-16 buffer; production source correctly uses `(const char *)entry->file_name`, but the source test expected no cast.
- **Fix:** assert the exact explicit cast at the call site. No production code change.
- **Regression:** OPEN until exact-head GATE-A passes `test_console_file_io.py` and continues to XEX2.
- **Lesson:** source contracts must reflect actual typed interfaces and explicit casts, not a simplified call spelling.


## e0033 — 2026-12-06 — Stream-reader test asserted the wrong NT offset type
- **Symptom:** Fast Track run 47571985725 failed at `tools/tests/test_stream_reader_contract.py:10` after GM1/MAP/TGX, gameplay, file I/O and TGX decoder checks passed.
- **Cause:** the test expected `const uint64_t byte_offset = offset;`; `platform_file.c` correctly bounds the offset against `INT64_MAX` and constructs `LARGE_INTEGER byte_offset = { .QuadPart = (int64_t)offset }` for `NtReadFile`.
- **Fix:** align the source assertion with the real NT API structure and explicit checked conversion. No production code change.
- **Regression:** OPEN until exact-head host suite passes and GATE-A reaches the XEX2 build.
- **Lesson:** source-contract tests must reflect platform API types, not an invented intermediate local variable.


## e0035 — 2026-12-06 — shared main.c fails strict XEX2 target matrix
- **Symptom:** Fast Track run 47573881277 passed Host tests, static analysis, R101, XSDK setup and SDL-xenon, then failed Build Stronghold XEX2 under -Wall -Wextra -Werror.
- **Observed diagnostics:** STRONGHOLD_PLATFORM_PATH_BYTES was undeclared in main.c; load_runtime_gm1_tileset and audit_runtime_gm1_registry were unused in targets that do not call them; runtime_map_world was set but not read in preview-only target compilation.
- **Cause:** one source file is compiled under K2, K3, Xenia-profile and normal-title definitions, but the GM1 helpers and world state did not follow those compile-time target boundaries. The platform path-size enum was private to platform_file.c despite a main.c caller.
- **Fix:** compile the live tileset visitor/loader only for K2; compile the full GM1 registry audit only in the normal title; guard StrongholdMapWorld declaration/reset in K2/K3 targets; move the single 512-byte platform path capacity declaration to platform_file.h.
- **Regression:** OPEN until a fresh exact-head XEX2 matrix builds K1/K2/K3/K4, StrongholdXbox360, StrongholdHD alias and Xenia profile, then passes retail import and R101 checks.
- **Lesson:** shared translation units must scope static helpers and state to each target's actual compile definitions; use one public platform contract for buffer capacities.

 
## e0034 — 2026-12-06 — K3 diagnostic target broke the XSDK build
- **Symptom:** Fast Track PR run 47573881277 passed host tests, static analysis, R101 and XSDK dependency/toolchain setup, then failed while compiling main.c for StrongholdK3, StrongholdXeniaProfile and StrongholdXbox360.
- **Compiler findings:** STRONGHOLD_PLATFORM_PATH_BYTES was not declared; the existing bounded path capacity is STRONGHOLD_BAKED_ATLAS_PATH_BYTES. With STRONGHOLD_K3_MAP_ONLY, the K3 preprocessor branch also removed the only references to shared GM1 helper functions and the runtime_map_world local, triggering -Werror/unused warnings.
- **Fix:** reuse the existing 128-byte baked-atlas path capacity for the GM1 registry path; retain compile-time references to the shared GM1 helpers inside the K3 branch's existing if (false) block; explicitly mark the K3-unused world object as read. No K3 runtime behavior is changed.
- **Regression:** OPEN until exact-current-HEAD GATE-A builds all requested XEX2 targets and advances through artifact hashing/upload.
- **Lesson:** every optional diagnostic target must compile the shared translation unit under its own preprocessor branch with -Wall -Wextra -Werror.


### e0034 status addendum — superseded by target-scoped fix
- The initial compile-only reference workaround recorded above was superseded before acceptance. Once the target-specific guards were applied, those K3 references became invalid because the GM1 helpers are intentionally not declared in K3.
- Authoritative correction: d0026 / S0005 scopes the live GM1 loader to K2, the registry audit to the normal title, and MAP-world state to targets that retain it. The path capacity is now the public 512-byte STRONGHOLD_PLATFORM_PATH_BYTES contract.
- Follow-up cleanup removes the temporary K3 no-op references and adds source-contract assertions for the actual target guards.
- Do not treat the original workaround as accepted. Current exact-head GATE-A remains the regression gate.


## e0036 — 2026-12-06 — GM1 registry and baked-atlas paths used each other's capacity constants
- **Symptom:** after a concurrent target-scoping update, the baked-atlas loader used the 512-byte platform path bound while the GM1 registry audit used the 128-byte baked-atlas bound.
- **Cause:** the prior edit replaced the first matching path declaration in main.c rather than the declaration inside audit_runtime_gm1_registry; the policy check only searched for the platform constant anywhere in main.c.
- **Fix:** restore STRONGHOLD_BAKED_ATLAS_PATH_BYTES in load_baked_tile_atlas_page and use STRONGHOLD_PLATFORM_PATH_BYTES in audit_runtime_gm1_registry. Strengthen test_workflow_policy.py to assert each constant in its owning function body.
- **Regression:** OPEN until fresh exact-head Host tests and strict XEX2 target matrix pass.
- **Lesson:** buffer contracts must be tested at the owning call site/function, not by a global substring search.


## e0038 — 2026-12-06 — workflow policy still expected the retired StrongholdXbox360 CMake target
- **Symptom:** the primary XEX target was renamed to StrongholdHD and the alias/self-copy was removed, but tools/tests/test_workflow_policy.py still split CMake source on add_executable(StrongholdXbox360) and required target_compile_definitions(StrongholdXbox360 ...).
- **Cause:** build-system rename landed without updating the source-contract test for the production target name.
- **Fix:** update only the CMake target-name assertions to StrongholdHD. Keep StrongholdXbox360.log as the runtime log filename; it is not an XEX target name.
- **Regression:** OPEN until fresh exact-head Host tests, XEX2 matrix and Xenia exact-artifact check pass.


## e0039 — 2026-12-06 — manual build workflow test expected retired XEX filenames
- **Symptom:** Fast Track run 47575620337 passed fast regression, lifter verification and most Host runtime tests, then tools/tests/test_manual_build_workflow.py failed because it required --xex build-xbox360/StrongholdXbox360.xex, --xex build-xbox360/default.xex and StrongholdXbox360.xex.
- **Cause:** the manual build workflow was migrated to the direct StrongholdHD CMake target and a single StrongholdHD.xex, but the safety-policy test retained the old two-XEX/default bootstrap contract.
- **Fix:** update the test to require the exact StrongholdHD XEX scan, retail import inspection, Aurora installation path and SHA-256; explicitly reject retired StrongholdXbox360.xex/default.xex references.
- **Regression:** OPEN until a fresh exact-head Host suite, static analysis, R101, XEX2 build/inspection and exact-artifact Xenia check pass.
- **Lesson:** one-XEX migration must update every manual-build policy assertion, not only Fast Track and distribution scripts.


## e0040 — 2026-12-06 — Platform file adapter and fake tests diverged from XSDK scalar ABI
- **Symptom:** GATE-A XEX compilation failed in platform_file.c: the XDK does not expose Win32 LARGE_INTEGER/.QuadPart members; NtReadFile/NtWriteFile offsets are const uint64_t *; the 32-bit target also diagnosed size_t > UINT32_MAX as always false under -Werror. The fake header retained a Win32 LARGE_INTEGER union, so test code mirrored the wrong ABI.
- **Cause:** production and test code modeled XDK file fields/offsets using a Win32 compatibility type instead of the pinned SDK declarations.
- **Fix:** use scalar uint64_t metadata and offsets end-to-end; remove LARGE_INTEGER from fake declarations/mocks; preserve INT64_MAX bounds; add conditional size_t narrowing validation and invalid high-offset tests for read/write/set-size.
- **Regression:** exact-head Host suite includes test_platform_file_xsdk.c and test_stream_reader_contract.py; acceptance awaits the next Fast Track run.
- **Lesson:** fake platform headers and their mocks must mirror the target SDK declarations exactly, not a convenient Win32 lookalike.
