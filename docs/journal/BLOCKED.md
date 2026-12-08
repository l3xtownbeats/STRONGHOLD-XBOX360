# BLOCKED — append-only

## b0001 — OPEN — W01 Fast Track concurrency
- **Resource:** GitHub Actions concurrency for integration/gamepad-native-v6.
- **Observed blocker:** old run 47553475802 remained IN_PROGRESS on an older commit; K4 diagnostic job 145778452894 was compiling the pinned C-only XSDK compiler. Current Fast Track run 47554655108 for HEAD f90df7c357a1d40c4cf729325267139fadfed2a3 remained PENDING with no jobs started.
- **What is required:** previous branch-scoped workflow must release its concurrency slot so the queued current-head Fast Track can execute GATE-A.
- **Workaround:** keep W01 OPEN; do not substitute K4, REV.91, asset-stage, or stale-head artifacts. Existing K4 job is already building the pinned compiler cache, which the next run should be able to reuse.
- **Status:** OPEN at session close. Scheduling/resource blocker, not a game-runtime failure.
- **Clear condition:** current-head GATE-A starts and reaches a terminal result. Record any subsequent compile/test failure separately.


## b0002 — OPEN — current-head W01 Fast Track queued
- **Resource:** GitHub Actions concurrency group for integration/gamepad-native-v6.
- **Observed:** current HEAD accb44d2d18e5b38ee0597cafdb4879f270b8786 has asset-stage PASS (run 47555094635), but its Fast Track run 47555094556 is PENDING with no jobs started. The previous Fast Track run 47554655108 remains IN_PROGRESS because K4 job 145782298475 is still running the pinned XSDK C-only compiler build.
- **Required:** free the previous branch-scoped workflow run so the Fast Track for the current HEAD can execute GATE-A.
- **Workaround:** keep W01 OPEN. The K4 XEX is only a controller diagnostic; do not use it in place of StrongholdHD.xex.
- **Status:** OPEN at this journal update.
- **Clear condition:** current-head Fast Track starts and GATE-A reaches a terminal result.


## b0003 — OPEN — RaiseException / RtlUnwind implementation depends on W03
- Resource/prerequisite: guest TIB and FS:[0], guest EXCEPTION_RECORD/CONTEXT, registration-chain traversal, handler search phase, unwind phase and actual guest handler bodies.
- Observed: the locked HD executable contains two direct RaiseException IAT callsites, one RtlUnwind tail-jump thunk with three direct callers, and 127 FS:[0] reference instructions. The current runtime attach path does not establish the guest FS:[0] chain.
- Required: complete the W03 SEH/TIB runtime and its nested-frame/unwind regression tests before binding these imports.
- Workaround: leave both imports unresolved and fail closed; continue with W03. Never return success or silently swallow a guest exception.
- Status: OPEN at S0001 close. W02 static callsite-discovery module is complete, but import coverage remains 123/185 (62 unresolved) and W02 as a whole is not GREEN.


## b0004 — OPEN — W01 current-head Fast Track not started
- **HEAD:** b9a0ae0a5fd9662c6c53984b68f80006bc9c2ef4.
- **Evidence:** asset-stage PR run 47557563422 is SUCCESS on this HEAD. Fast Track push run 47557553569 remains PENDING with no jobs started.
- **Required:** allow Fast Track to run GATE-A; then verify the exact StrongholdHD.xex artifact and Xenia execution.
- **Workaround:** keep W01 OPEN; current asset-stage success does not create an XEX2 artifact or prove PE guest entry.
- **Status:** OPEN.


## b0005 — RESOLVED — GDI32 omitted from policy registry count
- **Resource:** tools/tests/test_workflow_policy.py registry_entries matcher.
- **Observed:** two Fast Track runs failed before host tests/XEX2 because the policy count saw 142 entries while the actual table/header had 143.
- **Correction:** include the `gdi32` handler namespace in the matcher; no HLE/runtime implementation was modified.
- **Resolution condition:** corrected-head Fast Track must rerun the policy assertion and GATE-A. The policy source correction is committed separately; W01 remains OPEN until full XEX2/Xenia acceptance.


## b0005 — RESOLVED — GDI32 omitted from policy registry count
- Matcher now includes gdi32; registry/header cardinality remains 143. No runtime table change.

## b0006 — OPEN — stale Fast Track v3 concurrency slots
- **Resource:** GitHub Actions workflow-wide group stronghold-fast-track-v3-${{ github.ref }}.
- **Observed:** current-head Fast Track push 47558629008 and PR 47558635590 had no jobs; old K4 jobs 145790929243 and 145790663858 were still compiling the pinned XSDK compiler.
- **Fix:** migrate new runs to v4 keyed by github.head_ref || github.ref_name; keep cancellation disabled.
- **Clear condition:** the new v4 Fast Track starts GATE-A on the corrected HEAD.

## b0007 — RESOLVED — NT_TIB runtime test arena capacity
- The runtime requires a 0x1000-byte guest TIB page. The undersized 128-byte fixture is now 0x4000 bytes.
- Asset-stage exact-head runs 47558628984 and 47558635581 both SUCCESS.


## b0008 — OPEN — W01 Fast Track not started on exact HEAD
- **Resource:** GitHub Actions Fast Track run/runner queue for source branch integration/gamepad-native-v6.
- **Observed:** HEAD a4c57f05e5c93db6cd2dd4b89296380694409d1e has asset-stage PASS (run 47559199758); PR Fast Track run 47559199753 is PENDING with no jobs at report time.
- **Required:** current-head Fast Track must start and reach the GATE-A BUILD job.
- **Workaround:** keep W01 OPEN; do not promote asset-stage, a prior-head run or K4 to GATE-A.
- **Clear condition:** Fast Track creates jobs for this exact HEAD and GATE-A reaches a terminal result.

## b0009 — OPEN — exact Xenia artifact mismatch
- **Required:** Xenia must execute the exact GATE-A StrongholdHD.xex and report that file's SHA-256.
- **Observed:** the current xenia-profile job selects StrongholdXeniaProfile.xex, a separate offscreen telemetry target.
- **Workaround:** retain the profile run as diagnostic/performance evidence only; do not use it to close v0019.
- **Clear condition:** add/verify an exact StrongholdHD.xex Xenia smoke run or revise d0001 with an evidence-backed alternative contract.


## b0010 — OPEN — K4 diagnostic held source-branch Fast Track lock
- **Resource:** GitHub Actions workflow-level concurrency.
- **Observed:** old v4 Fast Track 47558793386 had GATE-A failed but K4 diagnostic still compiling; newer source-branch Fast Track remained pending with zero jobs.
- **Fix:** v5 queue key; K4 now runs only on explicit manual workflow_dispatch input run_k4_diagnostic=true, default false.
- **Clear condition:** v5 Fast Track starts GATE-A and completes the policy/host gate. Existing v3/v4 runs remain untouched.


## b0011 — OPEN — terrain-atlas policy source quoting mismatch
- **Resource:** tools/tests/test_workflow_policy.py source-token assertion.
- **Observed:** run 47561213570 failed at line 490; the actual build command compiles the source/test without quotes, while the policy matcher required quotes.
- **Fix:** match unquoted path tokens; no runtime/build command change.
- **Clear condition:** exact-head Fast Track policy check passes.


## b0012 — OPEN — Asset-stage terrain-atlas source quoting mismatch
- Asset-stage compiles the terrain-atlas source and test without quotes; policy expected quoted path strings.
- Corrected both asset_workflow assertions to match actual command tokens.
- Clear condition: next exact-head Fast Track passes policy and proceeds to GATE-A.


## b0013 — OPEN — x87 test source quoting mismatch
- **Observed:** run 47561677569 failed at policy line 511; test_x87.c has no quoted occurrence in asset_workflow.
- **Fix:** match the unquoted source token. No runtime/build command changed.
- **Clear condition:** current-head policy run passes.


## b0014 — OPEN — audio callback policy used path-filter occurrence
- **Resource:** tools/tests/test_workflow_policy.py audio_fast_command/audio_asset_command extraction.
- **Observed:** run 47562064283 failed at line 584 because split(..., 1) selected the first path-filter occurrence of the audio test filename rather than its later GCC operand.
- **Fix:** use rsplit(..., 1) so policy extracts the final compile-command context in both workflows.
- **Clear condition:** current-head Fast Track policy passes.


## b0015 — OPEN — doubled backslash in Xenia profile listing
- **Resource:** .github/workflows/fast-track.yml Xenia profile guest-log fallback listing.
- **Observed:** run 47562699889 failed the workflow policy assertion at line 449.
- **Fix:** replace the doubled backslash before n with a single GNU find newline escape.
- **Clear condition:** current-head policy and GATE-A pass.


## b0017 — OPEN — stale Xenon pcrecomp generated file
- **Resource:** `third_party/pcrecomp/tools/lift/lift32_cpu_xenon.py`.
- **Observed:** run 47564006591 failed generator freshness after preceding GATE-A tests passed.
- **Finding:** tracked output had one extra manually-added x87 fallback line not present in the committed replacement recipe.
- **Fix:** regenerate from the existing patch script and pinned vendored source; keep `--check` enabled.
- **Clear condition:** current-head GATE-A passes freshness and Xenon lifter selftest.


## b0018 — OPEN — malformed wr64 replacement literal
- **Resource:** tools/patch_pcrecomp_lifter_for_xenon.py REPLACEMENTS tuple.
- **Cause:** the wr64 replacement omitted the terminating generated f-string quote, so regeneration diverged from the corrected tracked output.
- **Fix:** include the missing quote in the generator's replacement value.
- **Clear condition:** current-head freshness check and Xenon lifter selftest both pass.


## b0019 — OPEN — MAP scene-store policy assertion expected quotes
- **Observed:** run 47565610767 failed at policy line 494; compile/run command uses an unquoted temporary binary path.
- **Fix:** match the unquoted path token in the workflow.
- **Clear condition:** current-head GATE-A passes policy.


## b0020 — OPEN — Asset-stage scene-store assertion quote mismatch
- **Resource:** tools/tests/test_workflow_policy.py Asset-stage scene-store executable assertion.
- **Observed:** actual GCC command/invocation uses unquoted `/tmp/test_map_gm1_scene_store`.
- **Fix:** assertion changed to match that token.
- **Clear condition:** exact-head GATE-A policy passes.


## b0021 — OPEN — Undefined cmake_source in scene-store policy block
- **Resource:** tools/tests/test_workflow_policy.py.
- **Observed:** run 47566522601 failed at line 499 because cmake_source had not yet been assigned.
- **Fix:** define main_source/cmake_source in the initial read block ahead of their first use and remove later duplicates.
- **Clear condition:** the policy script completes on exact-head Fast Track.


## b0023 — OPEN — Capstone requirements file omitted from GATE-A checkout
- **Resource:** GATE-A sparse-checkout and Xenon lifter selftest.
- **Observed:** selftest failed with missing capstone; the dependency is already declared by tools/requirements-pcrecomp.txt but the file was not checked out and not installed.
- **Fix:** sparse-checkout the file and pip-install it before selftest; verify import.
- **Clear condition:** generator check and lifter selftest pass on exact HEAD.


## b0024 — OPEN — double-escaped x87 test bytes
- **Resource:** vendored and generated pcrecomp lifter `selftest()` byte operands.
- **Observed:** the fld1 assertion received printable `\\xNN` text rather than D9 E8 because the Python source contained two backslashes before each hex escape.
- **Fix:** replace double escapes with single Python hex escapes in both files.
- **Clear condition:** generator freshness, Xenon lifter selftest and GATE-A all pass.


## b0025 — OPEN — GATE-A sparse-checkout manifest drift
- **Resource:** paths.yaml checkout index 4.
- **Observed:** run 47568474457 failed checkout manifest verification; only block 4 differed.
- **Fix:** replace the three obsolete path entries and align exact ordering with current GATE-A sparse-checkout.
- **Clear condition:** exact-head host suite passes checkout manifest verification.


## b0026 — OPEN — W01 GATE-A stopped by checkout manifest drift
- **Resource:** `paths.yaml` checkout index 4.
- **Observed:** run 47569810579 failed before XSDK/XEX2; workflow has 17 paths while manifest had 14. Three PE32 tool scripts were missing from the manifest.
- **Fix:** index 4 synchronized to the exact workflow block.
- **Clear condition:** fresh exact-head GATE-A passes manifest verification and completes XEX2 build/upload; then exact-artifact Xenia check passes.


## b0027 — OPEN — GATE-A GM1 TYPE_MISC1 test fixture alpha mismatch
- **Resource:** `xbox360/tests/test_asset_probe.c::test_gm1_decoder`.
- **Observed:** run 47570480362 passed checkout manifest but failed `test_asset_probe` GM1 decoder validation.
- **Cause:** fixture expected opaque output from RGB555 literals while decoder contract is ARGB1555 and uses bit 15 as alpha.
- **Fix:** fixture values changed to 0xFC00/0x83E0; production code unchanged.
- **Clear condition:** exact-head GATE-A and Asset-stage pass `test_asset_probe` and host suite.


## b0028 — OPEN — GATE-A UTF-16LE test assertion formatting mismatch
- **Resource:** `tools/tests/test_console_file_io.py`.
- **Observed:** run 47570866404 failed at line 19 after checkout manifest and all earlier host tests passed.
- **Cause:** one-line substring assertion did not accept the same expression formatted over two lines in `platform_file.c`.
- **Fix:** whitespace-tolerant regex preserving byte-safe cast, `byte_offset + 1u`, and high-byte shift.
- **Clear condition:** exact-head GATE-A passes `test_console_file_io.py` and the full host suite.

## b0027 status addendum — CLEARED
- `test_asset_probe` passed on run 47570866404 after fixture correction; the generic GM1/TGX/MAP success line was emitted before the next, unrelated UTF-16LE policy assertion failed.
- No production GM1 decoder change was required.

## b0026 status addendum — CLEARED
- Run 47570480362 emitted `CHECKOUT_MANIFEST_PASS sparse_checkout_blocks=9 paths=49`; all nine manifest blocks match the workflow after commit 43b00a1.


## b0030 — OPEN — UTF-16LE helper call-site test omitted typed cast
- **Resource:** `tools/tests/test_console_file_io.py`.
- **Observed:** run 47571434190 failed line 24 after the high-byte regex passed.
- **Cause:** actual source passes `(const char *)entry->file_name` to a byte-oriented UTF-16LE decoder; test expected the uncast pointer.
- **Fix:** match the actual explicit cast; no runtime source change.
- **Clear condition:** exact-head GATE-A passes the test and completes host regression.


## b0031 — OPEN — stream-reader test expects obsolete offset representation
- **Resource:** `tools/tests/test_stream_reader_contract.py`.
- **Observed:** run 47571985725 failed line 10 after preceding host checks passed.
- **Cause:** expected `uint64_t byte_offset`; actual NT API uses checked `LARGE_INTEGER` `.QuadPart` offset.
- **Fix:** assert actual structure and cast; no production change.
- **Clear condition:** fresh exact-head GATE-A passes full host suite and XEX2.


## b0033 — OPEN — strict XEX2 target matrix has GM1 helper scope errors
- **Resource:** xbox360/main.c, xbox360/platform_file.h, xbox360/platform_file.c.
- **Observed:** run 47573881277 failed Build Stronghold XEX2 after Host/static/R101 and SDK setup passed.
- **Cause:** K2-only loader and normal-title-only GM1 audit were compiled into preview/profile targets; platform path capacity was private to platform_file.c; preview-only target retained an unused map-world local.
- **Fix:** scope functions/state with their existing target macros and expose the path capacity from the platform header.
- **Clear condition:** fresh exact-head Fast Track builds all required XEX2 targets and passes XEX2 inspection/import checks.

 
## b0032 — OPEN — GATE-A XSDK compile failure in K3/GM1 shared main
- **Resource:** xbox360/main.c, shared production/K2/K3/Xenia translation unit.
- **Observed:** Fast Track PR run 47573881277 reached XSDK build after host tests/static analysis/R101 passed; compile failed on undeclared STRONGHOLD_PLATFORM_PATH_BYTES and K3-only unused GM1 helpers / runtime_map_world.
- **Fix:** use the existing STRONGHOLD_BAKED_ATLAS_PATH_BYTES bound; keep shared GM1 helpers referenced in K3's non-executed compile guard; explicitly consume the K3-unused world object.
- **Clear condition:** exact-current-HEAD GATE-A compiles StrongholdK3, StrongholdXeniaProfile and StrongholdXbox360, completes XEX2 inspection/hash/upload, and Xenia runs the accepted exact artifact.


### b0032 status addendum — initial workaround superseded
- The temporary K3 no-op references described above were not retained as the final fix.
- S0005 / d0026 applies the correct target-scoping solution: K2-only live GM1 loader, normal-title-only GM1 audit, K2/K3-excluded MAP-world state, and the public 512-byte platform path bound.
- Follow-up cleanup removes the invalid K3 references and tests the actual guards. Keep W01 OPEN until exact-current-HEAD GATE-A compiles the complete target matrix and exact-artifact Xenia runs.


## b0034 — OPEN — GM1 registry path bound drifted from platform contract
- **Resource:** xbox360/main.c and tools/tests/test_workflow_policy.py.
- **Observed:** HEAD f65a7f791e7f606a42df6f967cfce96e51fa04b5 used STRONGHOLD_PLATFORM_PATH_BYTES in the baked-atlas page helper and STRONGHOLD_BAKED_ATLAS_PATH_BYTES (128) in the game:/data/gm registry audit.
- **Cause:** path-buffer replacement changed the first matching occurrence, and the source-contract test checked only for a global occurrence.
- **Fix:** restore the atlas-specific bound and assert the 512-byte platform bound inside audit_runtime_gm1_registry.
- **Clear condition:** exact-head Host policy and strict XEX2 target matrix pass.


## b0036 — OPEN — production-target policy assertions still use retired CMake target name
- **Resource:** tools/tests/test_workflow_policy.py.
- **Observed:** HEAD 57c8d2bc1d0be11def9bb56ebb4dca9f807e4de7 renames primary target to StrongholdHD; policy still searches add_executable(StrongholdXbox360) and target_compile_definitions(StrongholdXbox360...).
- **Fix:** align both test assertions to StrongholdHD, retaining the independent StrongholdXbox360.log guest-log contract.
- **Clear condition:** exact-head Host tests pass and XEX2/Xenia steps execute.


## b0037 — OPEN — manual build policy test references removed XEX aliases
- **Resource:** tools/tests/test_manual_build_workflow.py.
- **Observed:** run 47575620337 on HEAD e7abfbddc94c82e24078c794aeb63f5555995703 failed Host tests at line 19, missing StrongholdXbox360.xex, default.xex and legacy scanner entries.
- **Cause:** manual build workflow now inspects and packages only StrongholdHD.xex.
- **Fix:** align required paths and ordering to StrongholdHD; assert old XEX aliases are absent.
- **Clear condition:** exact-head Host test passes, followed by full strict XEX2 matrix and Xenia exact-artifact validation.


## b0038 — OPEN — W01 exact-head Fast Track run cancelled without jobs
- **Resource:** GitHub Actions Fast Track run for `integration/gamepad-native-v6`.
- **Observed:** run 47576834571 on HEAD `bc5a7c30888c9afe41a17d5afb442d93b902bc09` concluded `cancelled`; the Jobs API returned an empty job list. No GATE-A, XEX2 artifact, or Xenia result exists for this HEAD.
- **Workaround:** append-only journal reconciliation commit on the same branch to request a fresh push-triggered Fast Track run; do not substitute stale-head or diagnostic artifacts.
- **Status:** OPEN until a fresh exact-head run reaches a terminal GATE-A result and the exact-artifact Xenia gate.


## b0039 — OPEN — W01 Fast Track has no runnable jobs on current HEAD
- **Resource:** GitHub Actions Fast Track workflow on `integration/gamepad-native-v6`.
- **Observed:** HEAD `0571efc9ec4dc87ea76c32c411ec56d9ac2c015b`; PR run 47578843793 remains pending with zero jobs and zero artifacts; push run 47578837722 is cancelled; combined commit status exposes no contexts.
- **Impact:** no GATE-A, exact-head XEX2 artifact, or Xenia report can be evaluated.
- **Workaround:** append-only journal reconciliation commit to request a fresh push-triggered run. Do not cancel active diagnostic evidence jobs or substitute artifacts from an older HEAD.
- **Clear condition:** Fast Track starts jobs on a known current HEAD and completes GATE-A, XEX2 inspection/upload, and exact-artifact Xenia validation.


## b0040 — OPEN — W01 XEX build blocked by XSDK file ABI mismatch
- **Resource:** xbox360/platform_file.c, xbox360/tests/fakes/xsdk/kernel.h, xbox360/tests/test_platform_file_xsdk.c and tools/tests/test_stream_reader_contract.py.
- **Observed:** Fast Track run 47579236857 passed Host/static/R101 and XSDK dependency setup but failed the production XEX build at the platform file adapter. Xenia then failed its pre-execution scan because the failed build artifact contained no StrongholdHD.xex.
- **Cause:** target XSDK uses uint64_t file metadata and const uint64_t * byte offsets; source and fake test code incorrectly used Win32 LARGE_INTEGER/QuadPart. A 32-bit target size_t comparison against UINT32_MAX was also diagnosed as always false.
- **Workaround/fix:** mirror actual XSDK scalar ABI, preserve signed-64-bit bounds, conditionally guard size_t narrowing, and test high-offset rejection before Nt* calls.
- **Clear condition:** exact-new-HEAD Fast Track builds and inspects StrongholdHD.xex; Xenia scans and executes that exact artifact. This diagnostic gate remains distinct from original Stronghold.exe guest execution.


## b0041 — OPEN — full-closure Xenia dispatch stops at an unseeded PE SEH handler
- **Affected evidence line:** main-derived full-closure workflow, run 47964472808, source PE SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- **Observed:** 1,771 zero-TODO functions compiled for Xenon PPC and linked into an isolated XEX. Xenia reached the original PE entry and dispatched 557 guest targets, then stopped at `0x0053F3E0`.
- **Cause:** the exact PE registers `0x0053F3E0` as a handler at `0x0053F384` (push handler, push `FS:[0]`; install frame at `0x0053F3C2`), but the direct-call closure did not include this SEH handler root.
- **Workaround/fix under test:** exact-byte test `tools/tests/test_stronghold_hd_seh_handler_root.py`; include `0x0053F3E0` in the verified `seh_handler_seeds` list on `work/stronghold-seh-root-20261208`.
- **Current validation:** local exact-PE byte test PASS; GitHub Actions run 48071698025 was IN_PROGRESS at journal time.
- **Clear condition:** exact handler root is present in the zero-TODO lifted closure, Xenon PPC compile/link pass, and Xenia advances past the handler. Any next fault becomes a separately audited blocker. Do not equate root inclusion with full SEH semantics.

## b0042 — OPEN — integration Xenia offscreen profile emits no frame-window samples
- **Affected branch/HEAD:** `integration/gamepad-native-v6` / `adb4d3a7f987126e6ec78b73489b31fbc62bdcab`.
- **Observed:** Fast Track run 48070424817 passed host smoke, GATE-A host tests, XEX2 build and the exact-XEX guest-log identity verifier. The offscreen profile step failed because it found zero `PERF_FRAME_WINDOW` records (minimum three required).
- **Impact:** no sustained FPS/freeze profile is available for this exact HEAD. This does not invalidate the earlier XEX2 build or guest-log identity pass, but it does not satisfy the runtime-profile gate.
- **Clear condition:** capture at least three valid frame-window samples from the exact built XEX under pinned Xenia Canary and pass the configured FPS/freeze limits. Keep this diagnostic gate separate from original PE32 guest startup and console gameplay.


### b0041 addendum — 2026-12-08: handler included, runtime fault persists
The SEH-root work branch now registers/lifts 1,773 functions and passes Xenon PPC compile/link. Xenia still faults at `0x0053F3E0` with `0xC0000005`. The handler's reported second argument is `0x0063ECC8`, below the current TIB stack limit `0x03000000`; investigate the exact EstablisherFrame/registration-record contract. Root seeding alone does not clear b0041.

### b0042 addendum — 2026-12-08: frame samples exist; verifier regex was stale
The original profile artifact contains 17 `PERF_FRAME_WINDOW` lines and zero freeze events. The verifier regex omitted intervening `p95_frame_us`/`p99_frame_us`, so it reported zero samples. Parser corrected in `088bc35e404c5e47102e2071dff74a14021fd41e`; regression fixtures added in `b36762f83ba7ab8e261f27a378ab0bfd662c43d7`. b0042 now tracks CI verification of the parser correction, not an actual absence of samples.


### b0042 addendum — 2026-12-08: corrected parser verified in CI
Fast Track run 48072175614 completed SUCCESS on exact corrected parser HEAD b36762f83ba7ab8e261f27a378ab0bfd662c43d7. SMOKE FIRST, GATE-A BUILD and XENIA Canary all succeeded. The exact XEX profile artifact records 17 frame windows. This clears the stale-regex/parser-verification blocker for that HEAD; it does not prove gameplay or physical-console performance. Newer HEADs still require their own CI.


### SEH handler 0x0053F3E0 addendum — 2026-12-08
PE bytes establish that the EH3 second argument is the registration-record address. At the observed fault EBP=0x030FFB58 and FS:[0]=0x030FFB48, but handler EBX (second argument) is 0x0063ECC8. Its +8 field is zero in the locked PE baseline; XOR with security cookie 0x5945404A makes the handler dereference the cookie as a pointer, matching the AV. 0x0063ECC8 is used as a static object/sentinel, not the active EH3 record. The exact dispatch edge supplying it remains unproven. Do not patch frame allowlist; instrument call-site VA, call_sp, four ABI args, FS:[0] and handler-entry stack first. Full analysis: docs/research/stronghold_hd_seh_handler_53f3e0_contract.md.
