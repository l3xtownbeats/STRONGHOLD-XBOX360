# PORTLOG — append-only

## [S0001] 2026-12-05 — W01 CI / XEX2 / Xenia
- **Status:** OPEN; W01 is BLOCKED on GitHub Actions scheduling. No GREEN claim.
- **Branch:** integration/gamepad-native-v6.
- **HEAD evaluated:** f90df7c357a1d40c4cf729325267139fadfed2a3.
- **Completed:** recovered the existing audit state; confirmed asset-stage PASS on this HEAD; fixed one compiler warning on the preceding atlas commit; traced and corrected two policy-test source-order defects on prior HEADs.
- **Not completed:** current-head GATE-A PASS, StrongholdHD.xex artifact, Xenia Canary execution of that artifact.
- **Blocking record:** b0001 in BLOCKED.md.
- **Open verification:** v0001-v0005 in TODO-VERIF.md.
- **Session report:** SESSIONS/S0001_W01.md.
- **Evidence excerpts:** LOGS/W01_CI_47553475802_47554540235.txt.
- **Next action:** resume W01 against the newest branch HEAD after the queued Fast Track starts; require artifact digest and Xenia report to refer to that same HEAD.


## [S0001] W01 addendum — 2026-12-05 — locale policy fix
- **Finding:** GATE-A on f90df7c357a1d40c4cf729325267139fadfed2a3 passed all compiled host/runtime/PE32/RU checks and then failed a final policy assertion requiring "Russian (Russia)".
- **Correction:** commit accb44d2d18e5b38ee0597cafdb4879f270b8786 aligns the policy with the native LOCALE_SNATIVELANGNAME CP1251 fixture. The HLE runtime itself was not changed.
- **Verification:** asset-stage run 47555094635 PASS on accb44d2d18e5b38ee0597cafdb4879f270b8786. Fast Track 47555094556 was pending with no jobs at report time.
- **W01:** remains OPEN until GATE-A emits the real XEX2 artifact and Xenia executes that exact artifact.


## [S0001] W02 addendum — 2026-12-05 — SEH import xrefs
- Added tools/tests/stronghold_hd_import_xref.py and seven synthetic tests. The scanner verifies the exact locked EXE SHA before parsing GNU objdump import/disassembly output.
- Verified RaiseException IAT VA 0x0055211C with CALL sites 0x00537031 and 0x0054CB5A.
- Verified RtlUnwind IAT VA 0x00552114 through thunk 0x0054E296, called from 0x005371F5, 0x00541046 and 0x00549C5B.
- Recorded 127 FS:[0] reference instructions; this is not a count of runtime frames.
- Current-head asset-stage run 47557289539 PASS and its log executes python3 tools/tests/test_stronghold_hd_import_xref.py.
- No SEH handlers were stubbed. W02 import implementation remains OPEN/BLOCKED on W03; next critical package is guest TIB/SEH.
- W01 remains OPEN: Fast Track run 47557289552 is pending, no current-head XEX2 artifact or Xenia run verified.


## [S0001] W01/W02 status addendum — current HEAD b9a0ae0
- Latest branch HEAD at journal update: b9a0ae0a5fd9662c6c53984b68f80006bc9c2ef4.
- Asset-stage on this exact HEAD: PR run 47557563422 PASS.
- Fast Track push run 47557553569: PENDING, no jobs started; no current-head GATE-A/XEX2/Xenia result yet.
- W02 static import-xref package: commit bc8a065110b82289a393c6cb8cf6d96f4701bf92; CI hook commit f5d7cb10c289021ed54caa62b05721a9f01d084d; seven scanner regression tests ran and passed in asset-stage.
- W02 static xref discovery is VERIFIED. RaiseException/RtlUnwind semantics and handlers remain OPEN/BLOCKED on W03.


## [S0002] 2026-12-06 — W01 GATE-A policy-count correction
- **Base HEAD:** 4041310b55e43e52802aae78798500b67b2b547d.
- **Prior failing runs:** push 47557289552 and PR 47557299677, both from source HEAD f5d7cb10c289021ed54caa62b05721a9f01d084d.
- **Failure:** both stopped at tools/tests/test_workflow_policy.py:70 before XSDK build/XEX2. The PR Xenia job failed downstream while downloading the absent build artifact; Xenia did not execute.
- **Root cause:** the export-count policy matcher omitted the GDI32 namespace. The source registry and header both contain 143 implemented exports; the filtered matcher counted 142 because GDI32!GetDeviceCaps was excluded.
- **Minimal fix:** add `gdi32` to the policy matcher. No runtime export or HLE behavior changed.
- **Current-head asset check:** run 47557678515 PASS on HEAD 4041310b55e43e52802aae78798500b67b2b547d; this does not execute the fixed Fast Track policy by itself.
- **New Fast Track:** push 47557672763 and PR 47557678559 are queued for the corrected descendant; W01 remains OPEN until GATE-A, XEX2 and exact-artifact Xenia acceptance complete.
- **Architecture boundary:** production CMake still excludes the x86 recomp/Win32-HLE objects from the shipping XEX. StrongholdHD.xex is a copy of the native StrongholdXbox360.xex; the separate Xenia profile target is diagnostic. This W01 package validates CI/build plumbing only, not execution of original Stronghold.exe through x86-to-PPC recomp.


## [S0002] 2026-12-06 — W01 GATE-A queue isolation
- **Current verified HEAD before this queue-only change:** 0b54107977d9dbc4389765ddd7bf1c84458f499c.
- **Asset regression:** push run 47558628984 and PR run 47558635581 completed SUCCESS on that exact HEAD. The previous 128-byte NT_TIB test fixture has been corrected to 0x4000 bytes; the direct guest-memory include is present and policy-checked.
- **Fast Track:** push 47558629008 and PR 47558635590 remained PENDING with zero jobs. Older push/PR K4 diagnostic jobs 145790929243 and 145790663858 remained IN_PROGRESS compiling the pinned C-only XSDK compiler.
- **Cause:** workflow-wide group v3 is keyed by github.ref. Push and PR merge refs for the same source branch use different group keys, creating duplicate compilers; older v3 jobs also retain their group slots while K4 builds.
- **Fix:** migrate to v4 keyed by `github.head_ref || github.ref_name`; push and PR events for one source branch are serialized together, and the new v4 namespace is isolated from stale v3 runs. `cancel-in-progress: false` remains unchanged; no active evidence run is cancelled.
- **W01:** OPEN until corrected-head Fast Track executes GATE-A, produces real StrongholdHD.xex XEX2, and Xenia reports execution of that exact artifact hash.


## [S0002] 2026-12-05 — W03 guest NT_TIB / FS:[0] base
- **Verified HEAD:** `0b54107977d9dbc4389765ddd7bf1c84458f499c`.
- **Host CI:** Native asset/TGX regression run 47558635581 SUCCESS; asset-stage confirms recomp_cpu, recomp_call, recomp_dispatch, and win32_hle_runtime PASS.
- Added checked guest FS reads/writes for 8/16/32-bit widths. Overflow, zero FS base and unmapped access fail with STATUS_ACCESS_VIOLATION.
- Runtime allocates an aligned 4-KiB guest NT_TIB page, reserves it as GUEST_REGION_RUNTIME before PE mapping, sets ExceptionList=0xFFFFFFFF and Self=fs_base, and leaves StackBase/StackLimit unset until a guest scheduler provides them.
- Added regression tests for FS widths/bounds and PE-load TIB reservation/attachment.
- **Still open:** only one main-thread TIB; no EXCEPTION_RECORD/CONTEXT dispatch, MSVC scope-table search, or unwind. RaiseException and RtlUnwind remain unresolved by design.
- **Next:** W04 — byte-verified exception registration-record walk, nested-frame validation, then search/dispatch and unwind as separate tested steps.


## [S0003] 2026-12-06 — W01 current-head CI and acceptance boundary
- **Verified branch HEAD:** a4c57f05e5c93db6cd2dd4b89296380694409d1e.
- **Host regression:** Native asset/TGX run 47559199758 completed SUCCESS on this exact HEAD. The log includes recomp_cpu, recomp_dispatch, win32_hle_runtime PASS and the Stronghold HD import-xref test invocation.
- **Prior GATE-A failure:** run 47558793386 on 3bdcd0b350bc9ea57bc537c3e5f236a922c58761 stopped before XEX2 at test_workflow_policy.py:57. The matcher did not accept the shell continuation backslash before test_recomp_flags.c.
- **Correction:** commit d4280ee07ccc292c4a509fb3b0e2c98d7558699a updates the policy regex to include the escaped shell continuation. Current-head asset-stage PASS confirms the corrected policy script.
- **Fast Track:** PR run 47559199753 is PENDING with no jobs started at report time. No current-head GATE-A XEX2 artifact or Xenia execution is recorded.
- **Artifact identity boundary:** CMake copies StrongholdXbox360.xex to StrongholdHD.xex; they are byte-identical native-title outputs. The production STRONGHOLD_SOURCES list excludes the PE32/x86-recompiler/Win32-HLE modules. The Xenia profile job selects StrongholdXeniaProfile.xex, not StrongholdHD.xex.
- **Status:** W01 OPEN. Host asset regression is green; GATE-A, same-artifact XEX2 hash and exact-artifact Xenia run remain OPEN.
- **Next:** allow Fast Track on the exact branch HEAD to reach GATE-A; then verify StrongholdHD.xex magic/size/SHA-256 and execute that exact file on Xenia. Do not treat the separate profile XEX as exact-artifact acceptance.


## [S0003] 2026-12-06 — W01 queue separation from optional K4
- **Current base HEAD:** 3133f93dca0b9512816410c6e7b82e47214d8dd6.
- **Observed:** Fast Track run 47558793386 had GATE-A fail at the policy assertion, while its unrelated K4 diagnostic job continued building the pinned XSDK compiler. Later v4 Fast Track for the updated source branch remained pending with no jobs because the earlier workflow still held the workflow-level v4 group.
- **Root cause:** workflow-level concurrency serialized the entire workflow run, including the 60-minute K4 diagnostic lane. A failed/finished GATE-A therefore did not release the source-branch queue while K4 continued.
- **Fix:** bump the required source-branch lock to v5 and make K4 opt-in through workflow_dispatch input run_k4_diagnostic (default false). Push/PR W01 runs skip K4; manual diagnostic runs can still request it.
- **Safety:** cancel-in-progress=false remains unchanged. Existing evidence runs are not cancelled; no runtime source code is modified.
- **Regression:** OPEN until v5 Fast Track starts GATE-A on the new HEAD and passes the exact-head policy/host suite.


## [S0002] 2026-12-05 — W04 bounded SEH registration-chain inspection
- **Verified source HEAD:** `3133f93dca0b9512816410c6e7b82e47214d8dd6`.
- **Host CI:** asset-stage run 47559470899 SUCCESS; log confirms `win32_seh: PASS`, `recomp_cpu: PASS`, `recomp_dispatch: PASS`, and `win32_hle_runtime: PASS`.
- Added a read-only walker for the x86 FS:[0] registration chain. It validates the two-DWORD Next/Handler prefix, mapped records/handler VAs, alignment, monotonic stack-link direction, duplicate/cycle rejection, a 128-record cap, and no partial output on insufficient caller capacity.
- Hostile-input coverage includes empty and two-record chains, output-capacity failure, self/backward links, unaligned/unmapped frames, unmapped handler, zero FS base, and the depth limit.
- Static xrefs on the exact PE support Next/Handler ordering at registration sites 0x00540F14 (handler 0x00540FA4) and 0x00549CAD (handler 0x00549C68). Additional scope/cookie data are explicitly not decoded yet.
- **Still OPEN:** exception record/context construction, actual handler ABI and scope-table semantics, handler dispatch/search, unwind state restoration. RaiseException and RtlUnwind remain unresolved; no fake success handlers.
- **Next:** W05 — recover and test actual handler/scope-table ABIs, then implement search and unwind as separate phases.


## [S0003] 2026-12-06 — GATE-A terrain-atlas policy matcher
- **Base HEAD:** 6f7c9fd08e65570a9044518ea7b820c1f00e6f5a.
- **Run:** GATE-A job 145802716267 in Fast Track run 47561213570.
- **Evidence:** preceding CPU, x87, guest-memory, SEH, recomp dispatch/call, lifted-function, Win32 HLE/TIB, USER32, PE32 bootstrap and Russian locale/mission tests passed. The final policy script failed at line 490.
- **Cause:** terrain-atlas C source and test are compiled in the workflow shell block without YAML quote characters, but policy assertions required the quoted path spelling.
- **Fix:** assert the actual unquoted source/test path strings in the workflow. The compile/run commands remain unchanged; asset-stage assertions retain their own expected spellings.
- **Regression:** OPEN until a new exact-HEAD Fast Track passes all policy checks and reaches XEX2.


## [S0003] 2026-12-06 — Asset-stage terrain-atlas policy matcher
- **Base HEAD:** b75257bec631ae66961015530b17e0877b9d5042.
- The Fast Track policy failed at line 490 and the preceding correction aligned its two source/test assertions with the unquoted Fast Track shell tokens.
- Static inspection of asset-staging-tests.yml found the same source/test pair unquoted in the GCC shell command and no quoted path-filter entries. The matching two asset_workflow assertions are now aligned to those exact tokens as well.
- No workflow command, compilation input, or runtime source code changed.
- **Regression:** OPEN until the next exact-head Fast Track runs the full policy test and advances to GATE-A/XEX2.


## [S0003] 2026-12-06 — x87 Asset-stage policy token
- **Base HEAD:** 708271321d97efcac9342addfde0bce46f6b0e63.
- **Run:** Fast Track 47561677569 (source HEAD 03d06d1f243d70f95f60383ef1f7b2aa634c18f5), GATE-A job 145804323624.
- **Evidence:** all preceding native/recompiler/SEH/HLE/PE32/RU tests passed; policy then failed at line 511.
- **Cause:** asset-staging-tests.yml contains a quoted path-filter for x87.c, but the test source test_x87.c is present only in an unquoted GCC shell command. The policy assertion required quotes around both.
- **Fix:** retain quoted source-file assertion and match test_x87.c as the unquoted shell token. No compile command or runtime source changed.
- **Regression:** OPEN until a new current-head Fast Track passes policy and proceeds to XEX2.


## [S0003] 2026-12-06 — Audio-leaf policy now inspects the GCC command
- **Base HEAD:** b4eb48c5a275822bfe044f5a836c69b7b66c2d40.
- **Prior failing evidence:** Fast Track run 47562064283, GATE-A job 145805882816, failed at policy line 584 after preceding host, recompiler, SEH, HLE, PE32 and RU-text tests passed.
- **Cause:** the audio leaf filename occurs in path filters before its GCC source operand. The policy used split(..., 1), so its last-eight-line window came from an unrelated YAML section, not the compiler command.
- **Fix:** use rsplit(..., 1) for both Fast Track and Asset-stage command extraction. This selects the final occurrence of the filename, which is the actual GCC command. No build command, runtime C code or compiler input changed.
- **Regression:** OPEN until a new exact-head Fast Track passes the full policy/host gate and reaches XEX2.


## [S0003] 2026-12-06 — Xenia profile find output escape
- **Base HEAD:** 8ef66a66b40c046156b54c1a2cee4ce8c6bc06a7.
- **Run:** Fast Track push 47562699889, GATE-A job 145807458542, failed at tools/tests/test_workflow_policy.py:449.
- **Cause:** the Xenia profile diagnostic used a doubled backslash before n in GNU find `-printf`, while the repository policy rejects doubled backslashes in workflow shell blocks.
- **Fix:** changed the format to a single GNU find newline escape. The separate exact-XEX block already used the single-backslash spelling.
- **Regression:** OPEN until a new exact-head Fast Track passes policy and reaches the XEX2 build.


## [S0003] 2026-12-06 — Regenerate Xenon pcrecomp lifter artifact
- **Base HEAD:** 2202ca5473f9287aa606c96e0ae75ba297f2ca7b.
- **Run:** Fast Track push 47564006591, GATE-A job 145811565033, passed fast regression, host tests and static analysis, then failed generated-lifter freshness check with `Xenon lifter is stale; rerun without --check`.
- **Cause:** tracked `third_party/pcrecomp/tools/lift/lift32_cpu_xenon.py` differed from deterministic output of `tools/patch_pcrecomp_lifter_for_xenon.py` applied to the vendored `lift32_cpu.py` by one redundant manually-added x87 fallback `RECOMP_TODO` line.
- **Fix:** tracked output is being set to the exact generator result. The generator and vendored upstream base remain unchanged; CI `--check` stays enabled.
- **Regression:** OPEN until a fresh exact-head Fast Track passes generator `--check`, Xenon lifter selftest, then XEX2.


## [S0003] 2026-12-06 — Fix Xenon lifter generator wr64 replacement
- **Base HEAD:** c102fd9886180ec0c1c848ce3e363a0facd8d4f0.
- **Finding:** the pcrecomp Xenon generator replacement for the non-XMM `wr64` path omitted the closing double quote in its replacement string. A manual correction in the tracked generated output restored it, but the generator itself would recreate malformed Python and fail the freshness gate.
- **Fix:** add the closing quote to the committed replacement literal. The tracked generated file already contains the correct output; no manual/generated runtime behavior change beyond keeping generator and output consistent.
- **Regression:** OPEN until GATE-A `patch_pcrecomp_lifter_for_xenon.py --check` and `lift32_cpu_xenon.py --selftest` both pass on the exact new HEAD.


## [S0003] 2026-12-06 — MAP GM1 scene-store policy token
- **Base HEAD:** 95bc13fec2e009e73d8c3ab80ae6420a20dd5bc1.
- **Run:** Fast Track PR run 47565610767, GATE-A job 145816888300, failed at tools/tests/test_workflow_policy.py:494 after the preceding fast host/recompiler/HLE/PE32/RU checks passed.
- **Cause:** the workflow compiles and runs `/tmp/test_map_gm1_scene_store_fast` as an unquoted shell token, while the policy assertion required literal quote characters.
- **Fix:** match the actual unquoted command token. The GCC compile/run command and the MAP scene-store test remain unchanged.
- **Regression:** OPEN until a fresh exact-head GATE-A passes fast policy and continues through the Xenon lifter freshness/selftest and XEX2 build.


## [S0003] 2026-12-06 — Align Asset-stage scene-store executable token
- **Base HEAD:** ed60fe93b061d16338f4a57a1335c56c0cd46d7d.
- The Fast Track scene-store temporary binary policy was already corrected to the actual unquoted shell spelling. The matching Asset-stage GCC command and invocation also use an unquoted `/tmp/test_map_gm1_scene_store` token.
- **Fix:** align the Asset-stage policy assertion with its actual command token. No compile/run command or C test changed.
- **Regression:** OPEN until current-head GATE-A passes the workflow policy and continues to the Xenon lifter freshness/selftest.


## [S0003] 2026-12-06 — Move policy source reads before MAP scene-store assertions
- **Base HEAD:** 0122772f2cc986888cb71e6d9ea8f50e6b255e98.
- **Run:** Fast Track PR run 47566522601 on HEAD 0122772f2cc986888cb71e6d9ea8f50e6b255e98, GATE-A job 145819502076, failed at test_workflow_policy.py:499.
- **Cause:** new MAP scene-store assertions referenced `cmake_source` and `main_source` before those names were assigned later in the script (near line 697).
- **Fix:** promote the two source reads to the top-level initialization block and remove their later duplicate assignments. Assertions continue to validate the same CMake source list and main runtime wiring.
- **Regression:** OPEN until exact-head GATE-A completes policy, generator freshness, lifter selftest, host tests and proceeds to XEX2.


## [S0003] 2026-12-06 — Include pcrecomp requirements in GATE-A checkout and install
- **Base HEAD:** 0220d18b90ddece7117a71ff9134a022b4c12282.
- **Run:** Fast Track run 47567025150, GATE-A job 145821037258, passed generator freshness then failed lifter selftest with `ModuleNotFoundError: No module named 'capstone'`.
- **Finding:** the project already declares Capstone in `tools/requirements-pcrecomp.txt`, but GATE-A sparse-checkout did not include that requirements file and no dependency-install step ran before selftest.
- **Fix:** include the requirements file in the GATE-A checkout, install it before Xenon lifter verification, and assert both checkout and install contracts in test_workflow_policy.py.
- **Regression:** OPEN until generator `--check` and lifter `--selftest` pass on a new exact HEAD and GATE-A advances to XEX2.


## [S0003] 2026-12-06 — Fix double-escaped x87 selftest byte literals
- **Base HEAD:** f98ff527b3786e05938da538f25577e7a092cca0.
- **Run:** Fast Track push 47567747816 on HEAD f98ff527b3786e05938da538f25577e7a092cca0, GATE-A job 145823301802. The generator freshness check passed; the Xenon lifter selftest failed because `D9 E8` was passed as literal backslash/x characters rather than opcode bytes.
- **Cause:** eight x87 selftest byte operands in both the vendored source and generated Xenon file used two backslashes before each hexadecimal escape. Python therefore constructed textual `\\xNN` bytes instead of machine bytes.
- **Fix:** reduce those escapes to one backslash in both selftest blocks. No expected helper assertions, x87 dispatch implementation or generator replacement behavior was weakened.
- **Regression:** OPEN until exact-head generator freshness and Xenon lifter selftest both pass, followed by GATE-A host tests and XEX2.


## [S0003] 2026-12-06 — Synchronize GATE-A checkout manifest
- **Base HEAD:** 16c01672e94e6319053f55087b09d26b0bc940e2.
- **Run:** Fast Track run 47568474457, host-test step, failed `verify_checkout_manifest.py` at checkout block 4.
- **Cause:** the actual GATE-A sparse-checkout list had 14 paths, while `paths.yaml` still listed three stale tool paths (`stronghold_hd_pe32_inventory.py`, `stronghold_hd_recomp_prepare.py`, `patch_pcrecomp_lifter_for_xenon.py`) and placed `third_party/pcrecomp` in a different order.
- **Fix:** set checkout index 4 in `paths.yaml` to the exact current workflow order. Checkout index 5 already matches the exact-XEX verifier/test sparse-checkout block.
- **Regression:** OPEN until a new exact-head host suite prints `CHECKOUT_MANIFEST_PASS` and GATE-A advances to static analysis/XEX2.


## [S0004] 2026-12-06 — W01 GATE-A checkout manifest correction
- **Verified base HEAD:** 3a0e038dd1292dd984eaa7d147e16a1d5327e5f1.
- **Fast Track PR run:** 47569810579 on this exact HEAD; SMOKE FIRST PASS, GATE-A failed in Host tests before XSDK/XEX2.
- **Failure:** `CHECKOUT_MANIFEST_FAIL expected_blocks=9 actual_blocks=9`, block 4 only. `paths.yaml` index 4 omitted three current GATE-A sparse-checkout entries: `tools/stronghold_hd_pe32_inventory.py`, `tools/stronghold_hd_recomp_prepare.py`, and `tools/patch_pcrecomp_lifter_for_xenon.py`.
- **Fix:** synchronize index 4 with the exact 17-path workflow block, preserving order; no runtime source or build command changed.
- **Artifact:** no XEX2 was built/uploaded; downstream Xenia exact-XEX job failed to download the missing build artifact. W01 remains OPEN.
- **Source verification:** extracted `Stronghold HD/Stronghold.exe` from the user's Library archive `Stronghold HD.rar`; 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` (matches locked HD PE32 input).
- **Architecture boundary:** production CMake still copies `StrongholdXbox360.xex` to `StrongholdHD.xex`; the target is a native diagnostic shell. The PE entry point is not among the registered lifted functions and the PE/HLE modules are not linked into the production target. No game execution claim.
- **Next:** fresh exact-head Fast Track must pass manifest, all host tests, static analysis, XSDK XEX2, then Xenia must execute the exact uploaded `StrongholdHD.xex` SHA.


## [S0004] 2026-12-06 — W01 GATE-A GM1 fixture correction
- **HEAD tested:** 43b00a1e1dea3c2f1c38ebd54f60b277fd11209a.
- **CI run:** Fast Track push 47570480362. `CHECKOUT_MANIFEST_PASS sparse_checkout_blocks=9 paths=49`; fast regression, Python syntax, Capstone install and Xenon lifter verification passed.
- **New failure:** Host tests stopped in `test_asset_probe` with `FAIL: GM1 interface, animation palette, RGB555, or bounds validation`.
- **Cause:** TYPE_MISC1 is decoded as ARGB1555 (alpha from bit 15), but the synthetic `raw_entry` fixture used `0x7C00` and `0x03E0` without alpha while expecting opaque pixels.
- **Fix:** encode opaque red/green as `0xFC00` and `0x83E0` in little-endian fixture bytes. Production decoder and runtime code are unchanged.
- **Regression:** OPEN until fresh GATE-A and Asset-stage execute the corrected fixture and continue beyond host tests.
- **Previous blocker:** b0026 checkout manifest mismatch is cleared by `CHECKOUT_MANIFEST_PASS` on this run.


## [S0004] 2026-12-06 — W01 GATE-A UTF-16LE source-contract matcher
- **HEAD tested:** b73c166315b2df636e21d5e3252cc392bec54ffc.
- **CI run:** Fast Track PR 47570866404. Checkout manifest PASS (9 blocks / 49 paths); fast regressions, Python syntax, Capstone install and Xenon lifter verification PASS.
- **GM1 fixture correction:** `test_asset_probe` now passes; host output includes `PASS: MLB/TEX, TGX RLE, GM1 sprites and diamond tiles, and MAP PKWARE-DCL preview decoding`.
- **Next failure:** `tools/tests/test_console_file_io.py:19` expected the UTF-16LE high-byte expression on one line; `platform_file.c` correctly formats it over two lines.
- **Fix:** change the source-contract assertion to a whitespace-tolerant regular expression. It still requires explicit byte casts, offset+1, and high-byte shift.
- **Regression:** OPEN until fresh GATE-A host suite passes and proceeds to XSDK/XEX2.


## [S0004] 2026-12-06 — W01 GATE-A UTF-16LE call-site contract
- **HEAD tested:** 6253e38925cff421a9723d32f9b7a8d2c61f93d2.
- **CI run:** Fast Track PR 47571434190; manifest PASS, all GM1/TGX/MAP and gameplay host binaries passed, and the normalized high-byte expression matcher passed.
- **Next failure:** `test_console_file_io.py:24` expected `utf16_ascii_name(entry->file_name, ...)` but actual source correctly casts the UTF-16 buffer to `const char *` for the byte-oriented helper.
- **Fix:** update only the source assertion to require the actual explicit cast at both call sites.
- **Regression:** OPEN until a fresh exact-head GATE-A passes the complete host suite.


## [S0004] 2026-12-06 — W01 stream-reader source contract
- **HEAD tested:** 624ebea610feea0671d513b8a85805af1389726a; Fast Track push run 47571985725.
- **CI:** all earlier GM1/MAP/TGX, gameplay, file I/O and decoder checks passed; host suite then failed `test_stream_reader_contract.py:10`.
- **Cause:** source-contract expected `uint64_t byte_offset`, while the actual Xenon-safe `NtReadFile` offset is a `LARGE_INTEGER` initialized from the checked `int64_t` offset.
- **Fix:** update only the assertion to match the actual NT API ABI and retain the explicit offset conversion check.
- **Source intake:** Library `Stronghold HD.rar` SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`, 132,672,590 bytes; 918 files + 6 directories, 247,952,164 extracted bytes, libarchive extraction completed without errors. `Stronghold.exe` inside and current conversation source file are byte-identical: 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- **Hash correction:** `6b645c...` identifies the RAR archive, not `Stronghold.exe`; the PE32 executable SHA-256 is `90436b...`.
- **Regression:** OPEN until fresh GATE-A passes full host suite and reaches XEX2.


## [S0005] 2026-12-06 — W01 GATE-A recovery: package test and XEX2 compile matrix
- **Package test repair commit:** c8a31eda7fb4433b930ab40a70338296cb352d4b.
- **GATE-A run:** 47573881277 on the package-test repair commit.
- **Passed:** SMOKE FIRST, Asset/TGX regression, early regressions, Python syntax, Capstone/pcrecomp dependencies, generated Xenon lifter selftest, full Host tests, Host static analysis (-fanalyzer), R101, XSDK setup/compiler verification, XSDK libraries and pinned SDL-xenon build/cache verification.
- **XEX2 failure:** shared main.c target matrix failed under -Werror. Exact errors were missing STRONGHOLD_PLATFORM_PATH_BYTES, unused K2 live-GM1 visitor/loader and normal-title GM1 registry audit in other targets, and unused StrongholdMapWorld state in preview-only compilation.
- **Fix:** target-scope GM1 helper and audit definitions; guard world-state declaration/reset for K2/K3; publish the 512-byte platform path capacity from platform_file.h and remove its duplicate private enum entry from platform_file.c.
- **No false acceptance:** the failed build produced no valid StrongholdHD.xex artifact; the uploaded diagnostics artifact is not a release XEX2.
- **Next:** fresh exact-head GATE-A must compile every XEX target, inspect XEX2 headers/import tables, pass R101, and then execute the exact StrongholdHD.xex artifact in Xenia.


## [S0006] 2026-12-06 — W01 reconcile K3 compile guards
- **Base HEAD:** 99b5ed7aea7fd89acc540719d66912925b63f9b0.
- **Finding:** the first K3 warning workaround added dead references to GM1 helpers and MAP-world state. The concurrent target-scoping fix in S0005/d0026 correctly removes those declarations from K3, so retaining the dead references would itself cause undeclared-symbol errors.
- **Correction:** remove the temporary K3 no-op references; use the authoritative 512-byte STRONGHOLD_PLATFORM_PATH_BYTES contract; retain the K2-only loader, normal-title-only audit and K2/K3-excluded MAP-world guards.
- **Regression:** added Fast Track policy assertions for the actual compile guards and path-capacity contract. Exact-head GATE-A is pending; no XEX2 or Xenia acceptance is claimed.


## [S0005] W01 addendum — distinguish atlas and platform path buffers at call sites
- **Base HEAD:** f65a7f791e7f606a42df6f967cfce96e51fa04b5.
- **Finding:** concurrent change used 512-byte STRONGHOLD_PLATFORM_PATH_BYTES for the baked-atlas helper and 128-byte STRONGHOLD_BAKED_ATLAS_PATH_BYTES for original GM1 resource paths.
- **Fix:** restore the baked-atlas-specific bound in load_baked_tile_atlas_page and use the public 512-byte platform bound in audit_runtime_gm1_registry.
- **Test strengthening:** policy now inspects each owning function body, preventing a global unrelated occurrence from satisfying the contract.
- **Next:** fresh exact-head Fast Track must pass Host/static/R101/XEX2 and exact-artifact Xenia.


## [S0005] W01 addendum — align policy test with direct StrongholdHD CMake target
- **Finding:** CMake and build workflow now use one primary executable target StrongholdHD, emitting one StrongholdHD.xex; old StrongholdXbox360-to-StrongholdHD self-copy was removed.
- **Failure risk:** tools/tests/test_workflow_policy.py still parsed the retired StrongholdXbox360 target and required its old STRONGHOLD_XSDK_TARGET compile-definition line.
- **Fix:** update those two CMake assertions to StrongholdHD. Preserve StrongholdXbox360.log because the guest logger's file name is a runtime interface, not the XEX target name.
- **Validation:** policy diff checked; fresh exact-head Fast Track is required.


## [S0005] W01 addendum — align manual build regression test with one-XEX policy
- **Fast Track run:** 47575620337 on HEAD e7abfbddc94c82e24078c794aeb63f5555995703.
- **Passed before failure:** early fast regressions, generated Xenon lifter selftest, all GM1/MAP/TGX fixtures, camera/gamepad/RTS host tests, runtime file API and HLE/PE32 tests, R101 host checks, Xenia profile parser contract.
- **Failure:** tools/tests/test_manual_build_workflow.py required retired StrongholdXbox360.xex and default.xex scanner/package entries.
- **Fix:** manual build workflow test now requires the single StrongholdHD.xex XEX2 inspection, scanner, Aurora installation and checksum, and asserts obsolete aliases are absent.
- **Artifact state:** Host fail-fast prevented XSDK/XEX2; no real XEX2 artifact or exact Xenia execution was produced by this run.
- **Next:** exact-head Host/static/R101, XEX2 matrix and exact-artifact Xenia TITLE_START.
## [S0006] 2026-12-06 — Reject duplicate and overlapping PE32 relocation targets
- **Implementation commit:** 9e8a0cadfe50eb9bf88cacc083a6982adc8763e3.
- **Regression commit / current source HEAD:** 80743e48fbdd8df3a742f733605d5d66adcc5688.
- `xbox360/pe32_image.c` now tracks bytes covered by HIGHLOW relocation targets in a bounded bitset and rejects duplicate or partially overlapping 4-byte fixup ranges before the staged image can be committed.
- `xbox360/tests/test_pe32_image.c` adds duplicate-target (`0x1010` / `0x1010`) and partial-overlap (`0x1010` / `0x1012`) fixtures. Both require the entire destination guest arena to remain byte-for-byte unchanged after rejection.
- GitHub read-back verified both updated blobs: `e01e6986806e34859595197a5f2fa1daa3e18cea` (implementation) and `35e31e7bc2be8fc8a6b7587ecc35598573cf9b6a` (tests).
- CI for the new commit has not reported a workflow run or status yet; no local compile, sanitizer, XDK build, Xenia run or console test is claimed.
- Remaining GATE-C3 work includes full relocation hostile-input matrix, IAT alignment/writable-section validation and full-buffer atomicity for all rejection paths.
## [S0006] 2026-12-06 — Reject unaligned Win32 IAT slots
- **Implementation commit:** cf50f2605c4a3de0c7e66e5938b86dd912138408.
- **Regression commit:** 85f282872286634974e92eb3548e54e8da50645d.
- `xbox360/win32_imports.c` now rejects IAT addresses that are not 4-byte aligned during the all-import preflight, before any IAT write.
- `xbox360/tests/test_win32_imports.c` adds a non-overlapping unaligned-slot case and confirms the earlier IAT slot remains unchanged.
- GitHub read-back verified implementation blob `2302718fdd1f11e866ad36f8c5364682b6c812fa` and test blob `daa2f5cb2e63eb2aa200d64578d969d3d658f433`.
- No CI result is available yet for these commits; compilation and runtime validation remain pending.


## [S0007] 2026-12-06 — W01 exact-head GATE-A retry
- **Base HEAD:** bc5a7c30888c9afe41a17d5afb442d93b902bc09 on `integration/gamepad-native-v6`.
- **Source identity:** Library archive `Stronghold HD.rar`, 132,672,590 bytes, SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`; extracted `Stronghold.exe`, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`. Prior journal records successful full extraction and byte-identical source verification.
- **CI finding:** Fast Track run 47576834571 for this HEAD is `cancelled` and contains no jobs. It produced no GATE-A result, XEX2 artifact, or Xenia report.
- **Architecture finding:** current `xbox360/CMakeLists.txt` explicitly excludes PE32 loader/recompiler/HLE modules from the production XEX. The present `StrongholdHD.xex` remains a native diagnostic/asset-runtime title; it is not original Stronghold.exe guest execution.
- **Action:** journal-only exact-head retry commit; rely on the branch push trigger for a fresh Fast Track run. No runtime source changed.
- **Status:** W01 OPEN; no XEX2/Xenia/console acceptance claimed.


## [S0008] 2026-12-06 — W01 exact-current-HEAD queue recheck
- **Branch HEAD checked:** `0571efc9ec4dc87ea76c32c411ec56d9ac2c015b` on `integration/gamepad-native-v6`.
- **Fast Track PR run:** 47578843793, event `pull_request`, status `pending`; Jobs API returned zero jobs and Artifacts API returned zero artifacts.
- **Fast Track push run:** 47578837722, event `push`, conclusion `cancelled`; no job/artifact evidence.
- **Combined commit status:** no status contexts reported for this HEAD.
- **Conclusion:** W01 remains OPEN/BLOCKED before GATE-A scheduling. There is no exact-head XEX2 artifact and no exact-artifact Xenia execution to validate.
- **Action:** append-only journal reconciliation commit to request a fresh push-triggered Fast Track run; no runtime source or build configuration changed.
- **Architecture boundary:** current production CMake still excludes the PE32 loader/recompiler/Win32-HLE path. Even a future diagnostic XEX2 build must not be reported as original Stronghold.exe guest execution.


## [S0009] 2026-12-06 — W01 GATE-A XSDK file ABI correction
- **Base HEAD:** 4dbf3e2746acef040d8a7424ae56852da60c08a8 on integration/gamepad-native-v6.
- **Prior Fast Track evidence:** run 47579236857 passed early regressions, generated lifter verification, Host tests, Host static analysis, R101, pinned XSDK dependency setup and SDL-xenon setup, then failed the production XEX build in xbox360/platform_file.c. The follow-on Xenia job did not execute Xenia; its pre-execution scan failed because the uploaded artifact had no StrongholdHD.xex.
- **ABI diagnosis:** the pinned XSDK represents file metadata as uint64_t and declares NtReadFile/NtWriteFile byte_offset as const uint64_t *. LARGE_INTEGER is not available in the target SDK. The XDK cross-target size_t is 32-bit, so comparing it directly against UINT32_MAX is an always-false -Werror.
- **Fix in this package:** remove LARGE_INTEGER from the runtime adapter, fake header and test mocks; use scalar uint64_t fields/offsets; reject values above INT64_MAX; conditionally check size_t narrowing only on hosts with size_t wider than uint32_t; add invalid high-offset read/write/set-size regressions; update the stream-reader ABI contract.
- **Current-head CI:** HEAD 4dbf3e2746acef040d8a7424ae56852da60c08a has a successful Native asset/TGX run 47580149764, but its Fast Track push run 47580149750 was cancelled. No current-head GATE-A, XEX2 or Xenia acceptance exists.
- **Architecture boundary:** production CMake still excludes the PE32/recompiler/Win32-HLE guest path. No original-game execution is claimed.
- **Next:** exact-new-HEAD Fast Track must pass Host/static/R101, build and inspect the XEX2, then Xenia must scan and execute that exact artifact. W01 remains OPEN.


## [S0010] 2026-12-06 — PE32 import thunk alignment and real IAT section audit
- **Pinned source:** `Stronghold.exe`, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`; extracted and parsed from the user's archived HD input.
- **Binary finding:** the executable has four sections. Its IAT data directory is RVA `0x00152000`, size `0x31C`, and lies entirely in read-only `.rdata` (`Characteristics=0x40000040`). The import directory is RVA `0x00164264`, size `0x12C`, also in `.rdata`. The PE contains 14 DLL descriptors and 185 non-terminating import thunks.
- **Permission decision:** do not require `IMAGE_SCN_MEM_WRITE` for `FirstThunk`; that would reject the actual Stronghold HD executable. The current flat guest arena has no PE page-protection model. If page protections are added, IAT patching must use a narrow loader-only write window and restore read-only protection.
- **Implementation:** `pe32_image.c` now rejects an unaligned import-directory RVA and unaligned `OriginalFirstThunk`/`FirstThunk` arrays before walking them. This is separate from the existing binder-side per-slot alignment and overlap checks.
- **Regression:** added malformed OriginalFirstThunk and FirstThunk fixtures; changed the synthetic `.idata` section to read-only while retaining the end-to-end import-binding assertions.
- **Commits:** implementation `a8f413aae51342cbdda09eb847e6a91252d721a8`; thunk alignment tests `98b92f6b62c497a4150fb2a5158390a5e43fbfa9`; read-only IAT fixture `4df14a011df17c747e7f190a1a011d7e4d80e115`; audit `d9c5ebdc37782e44da36b57f220ce5509f9eaf32`.
- **Read-back:** source blob `047d55e240e4efa2b7dc64166b87bfb6dcf77a7a`; test blob `3a020d5eba14e510d449a44314e94ce81bba403b`.
- **Validation state:** exact branch HEAD is the audit commit plus this journal update once committed. No CI run or host test result is currently available for these new changes; no XEX2, Xenia or console acceptance is claimed.
- **Status:** GATE-C3 import-walker hardening remains OPEN pending exact-head CI. Original game execution remains unproven.


## [S0011] 2026-12-06 — GATE-C3 malformed relocation block atomicity matrix
- **Test commit:** `eb555a6b0c6f148c1286d28e26f4d1f135887586`.
- **Coverage added:** relocation blocks with undersized length, odd length, length beyond the directory, truncated trailing block header, unaligned page RVA, page RVA at SizeOfImage, target in an unmapped section gap, and HIGHLOW target crossing the image end.
- **Atomicity assertion:** each hostile input attempts mapping at a nonpreferred base and checks every byte of the destination guest arena remains `0xA5` after rejection.
- **Scope:** tests only; relocation implementation unchanged. Existing unsupported-type and duplicate/partial-overlap cases remain registered in the same PE32 test executable.
- **Validation:** GitHub source update accepted; exact-head CI/host test execution has not yet been reported. No test PASS, XEX2, Xenia or console result is claimed.
- **Status:** GATE-C3 remains OPEN pending exact-head execution of the host PE32 suite and downstream build gates.


## [S0012] 2026-12-06 — Fast Track policy drift fix and current execution boundary
- **Observed CI evidence:** Fast Track run `47582277074` (PR merge commit `c6f1726bf1dd0cfe658be62cf89fbdf62b89a180`) completed its early regression suite, including `PASS: bounded PE32/i386 image map and import inventory`, then stopped in `tools/tests/test_workflow_policy.py` at a stale literal expecting `STRONGHOLD_WIN32_HLE_IMPLEMENTED_EXPORTS = 143`. The current registry header and source table contain 144 implemented exports. Because this policy assertion failed, later host/static/XSDK build steps were skipped and no XEX2 was produced. Xenia then failed at artifact download; it did not execute the game.
- **Fix:** removed the stale duplicate literal check and made the registry-pair count compare against the parsed authoritative export count in `xbox360/win32_hle_registry.h`. The existing independent registry-entry count check remains.
- **Commits:** `d1a11ce9c889024d15869ca1adec2b8883fab21b` (remove stale literal); `1b623750ef70a3ca567736951bbe247040eca872` (derive registry-pair policy count).
- **Read-back:** policy blob `1af5479ee407ff0fde10aa8843f275ec210c913a`.
- **Current validation:** the failing CI log proves early Fast Track host regressions and PE32 image/import inventory test completed successfully on the prior merge commit, but does not validate the subsequent policy fix. No workflow run/status has yet appeared for the new exact branch HEAD. No XEX2, Xenia execution, physical Xbox 360 test or release artifact is claimed.
- **Build graph correction:** `xbox360/CMakeLists.txt` currently includes PE32 image/loader, recomp CPU/call/dispatch, Win32 imports/HLE, SEH, guest memory/heap and bootstrap sources in the production `StrongholdHD` target. However, `main.c` still does not load `Stronghold.exe` or call `stronghold_pe32_bootstrap_load/step`; bootstrap requires registered lifted functions for entry-point execution. The target's source inclusion is not proof of guest game execution.
- **Current game-compatibility blocker:** the pinned executable import inventory contains 185 thunks; 144 non-clock registry exports plus 9 clock exports are implemented, but only 123 of the 185 imports match those registrations under the documented crosswalk. Remaining 62 imports and full entry-rooted lifted control flow still block original-game startup.
- **Next gate:** obtain a fresh exact-HEAD Fast Track run after the policy fix; resolve any newly exposed host/static/XSDK errors before adding production bootstrap wiring. Do not mark the port playable until all imports, required lifted functions, entry-point control flow, runtime services, graphics/audio/input integration and Xenia/console tests are evidenced.

## [S0013] 2026-12-08 — W05 locked PE handler/scope-table audit
- **Exact input:** Stronghold.exe, 2,787,616 bytes, SHA-256 90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0; derived from the verified Stronghold HD.rar archive, whose container SHA remains separately recorded.
- **New audit:** tools/tests/stronghold_hd_seh_semantics.py parses the PE32 section table, reads the 32-byte .rdata template at VA 0x0055C314 with bounded RVA mapping, disassembles via GNU objdump and checks 100 exact instruction addresses.
- **Findings:** RaiseException call sites 0x00537031 and 0x0054CB5A; handlers 0x00540FA4 and 0x00549C68; two local state-table walkers with 12-byte entries but base biases 0x10 and 0; callback trampoline 0x00549D5D/0x00549D7C; RtlUnwind callers 0x005371F5, 0x00541046 and 0x00549C5B.
- **Synthetic tests:** PE raw-RVA bounds, the exact template, changed handler/scope instructions, and changed RtlUnwind target fail closed. Both tools are included in asset-stage and Fast Track path filters and test commands.
- **CI:** Native asset/TGX run 47966433016 completed SUCCESS on commit f87b83f7d6c6ef1a3d7819f0263b29584e11d89a. Job log includes execution of python3 tools/tests/test_stronghold_hd_seh_semantics.py.
- **Not implemented:** no RaiseException frame search, guest exception/context construction, handler ABI invocation or RtlUnwind state restoration. Both imports remain unresolved and unbound.
- **Next:** W06 — decode the two handler dispatcher-context/registration layouts, implement guest exception dispatch and unwind in separately testable phases, then bind imports only after nested-frame/continuation tests pass.
- **W01 status:** previous exact XEX/Xenia acceptance belongs to the b2866 predecessor; the newest Fast Track for current branch tip is pending, so no latest-head XEX or Xenia result is claimed here.


## [S0014] 2026-12-08 — W06: exact SEH handler root and full-closure runtime fault
- **Timestamp:** 2026-12-08T18:35:11+05:00.
- **Input:** extracted original Stronghold HD `Stronghold.exe`, 2,787,616 bytes, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`.
- **Recovered prior CFG artifact:** run 47607603461 / artifact 15970540485 / ZIP SHA-256 `9194afb7aabcf8f528e0b697c016370d549bb998de12e9d666ccc59e2e7e90dd`; 7,434 catalog rows, 2,059,552 instructions, reported code coverage 96.41%. The artifact is catalog-only. Its single reviewed leaf `0x0054AAC5` passed 2,007 differential cases.
- **Full closure evidence from main:** run 47964472808, HEAD `22e1defe85602ea9148616a45a363424dd8e7045`; 1,771 functions lifted with zero TODO/exception, 25,615,250 generated C bytes, host compile PASS, Xenon PPC compile PASS, isolated XEX link PASS. Xenia then faulted at guest VA `0x0053F3E0` after 557 dispatches.
- **Root cause:** exact PE code at `0x0053F384` pushes handler VA `0x0053F3E0`, pushes `FS:[0]`, and later installs the frame at `0x0053F3C2`. The handler is a real catalog start (171 bytes, 27 CFG blocks) but was absent from the 1,771-function closure.
- **Local regression test:** `tools/tests/test_stronghold_hd_seh_handler_root.py` checks the locked PE hash and exact handler-registration/prologue bytes; local run PASS.
- **Corrective branch:** `work/stronghold-seh-root-20261208`; commits `53053ba5bb1ed8607b364f4c5a227d09a33ddae5` (test) and `23196bc75d21b6c4e92f49d294e609984416c32f` (seed verified handler root). Workflow run 48071698025 was IN_PROGRESS at journal time. No CI/Xenia result yet.
- **Integration branch Fast Track:** run 48070424817 at HEAD `adb4d3a7f987126e6ec78b73489b31fbc62bdcab`: host smoke and GATE-A/XEX2 PASS; exact-XEX guest-log check PASS (811,008 bytes, SHA-256 `1137e7ee039d4cbcb7fd9399114940271ee24e1ea9b6b05fa4e9f330d3fb37df`); separate offscreen profile failed because it recorded zero `PERF_FRAME_WINDOW` samples (3 required).
- **Branch separation:** the full-closure SEH-root fix is on a main-derived work branch and has not been merged into `integration/gamepad-native-v6`. The integration XEX diagnostic does not establish original PE guest execution.
- **Status:** W06 remains OPEN. Next: poll run 48071698025; confirm `0x0053F3E0` is zero-TODO lifted and inspect the next exact Xenia trace. Keep SEH, original startup, gameplay, physical console and release gates OPEN.


## [S0015] 2026-12-08 — W06: SEH root lifted; handler ABI/frame fault remains; Xenia profile parser fixed
- **Timestamp:** 2026-12-08T18:39:20+05:00.
- **Full-closure run:** 48071698025 on `work/stronghold-seh-root-20261208`, HEAD `23196bc75d21b6c4e92f49d294e609984416c32f`: exact PE handler audit PASS; closure registers/lifts 1,773 functions; host compile, Xenon PPC compile and isolated XEX link PASS. Xenia still FAILS at `0x0053F3E0`, exception `0xC0000005`.
- **Delta:** fault registers changed from pre-seed run (`EAX=0xAC52C42C`) to `EAX=0x5945404A`; function is now in the closure, but execution still faults. The trace reports function-level EIP, so the exact failing instruction remains unconfirmed.
- **Frame evidence:** FS TIB head `0x030FFB48`, stack bounds `0x03000000..0x03100000`; handler call context reports `EBX=0x0063ECC8`, outside those stack bounds. `win32_seh_dispatch.c` has no PE-specific frame-range entry for `0x0053F3E0` and can use a synthetic range fallback. This is the next ABI/frame investigation target, not a proven root cause.
- **SEH conclusion:** seeding the function was necessary but insufficient. Audit the exact registration record and expected EstablisherFrame before changing frame offsets. Do not mark SEH fixed.
- **Integration profile parser:** `088bc35e404c5e47102e2071dff74a14021fd41e` accepts optional p95/p99 fields; `b36762f83ba7ab8e261f27a378ab0bfd662c43d7` adds percentile and legacy-format tests.
- **Actual profile artifact:** run 48070424817 artifact 16172097448 has 17 valid `PERF_FRAME_WINDOW` samples and zero freezes. Old regex rejected them because it expected `max_frame_us` immediately after `avg_frame_us`. Local regex check matched all 17 and both formats. This is a generated Xenia diagnostic fixture, not Xenon performance; the log ends with GPU fence timeout after 17 windows.
- **Current integration validation:** Fast Track 48072175614 at HEAD `b36762f83ba7ab8e261f27a378ab0bfd662c43d7` was PENDING. Older run 48071886066 was still IN_PROGRESS, so corrected run had not started. No CI pass claimed.
- **Status:** parser correction committed; CI pending. Full-closure handler root included, but Xenia still faults. Original startup, Mission 1, physical console and release remain OPEN.


## [S0016] 2026-12-08 — Sourcehold upstream audit for Stronghold HD Xbox 360
- Upstream `sourcehold/Sourcehold`, master HEAD `779cc325103148eb85f1ae16790c196d50d5059e` (2024-07-08); GitHub reports MIT; README says early-stage and frozen pending Definitive Edition.
- Static review of 218-file tree and parsers, world/map/building, ECS, rendering, audio, events, GUI, CMake and CI. No code copied.
- Useful independent references: TGX RLE, GM1 seven-type/tile-atlas parser, PKWARE map-preview decompression, MLB strings, UI atlas indices and mission-1 asset paths.
- Hard limits: map preview only; CRC32 stub; GameMap terrain randomized; World is debug scene; Building methods stub; ECS manager empty; ANI chunks skipped; GUI/campaign incomplete.
- Platform mismatch: SDL2/OpenAL/FFmpeg/EnTT desktop/mobile stack; no Xenon/XDK/xSDK/XEX support or Xbox validation.
- Decision: preserve xSDK + direct Xenos + PE32 recomp architecture. No wholesale port/dependency import. Use TGX/GM1/MLB as independent references for bounded parser differential tests against locked Stronghold HD assets.
- Detailed report: `docs/research/sourcehold_porting_assessment.md`.
- No game gate closed; no playable-release claim.

## [S0017] 2026-12-08 — Sourcehold comparison mapped to existing native decoders; exact-XEX CI evidence reconciled
- **Branch/HEAD before journal commit:** `integration/gamepad-native-v6` / `b1234af981da0cb616ed19797e6135a3d2b958b4`.
- **Sourcehold result:** upstream master `779cc325103148eb85f1ae16790c196d50d5059e` is the same immutable Sourcehold reference already named in our TGX/GM1 integration documentation. New audit `docs/research/sourcehold_porting_assessment.md` records why only its CPU-side decoders/UI resource tables are useful and why its desktop renderer/world/ECS are not port candidates.
- **Existing implementation comparison:** our `xbox360/tgx_decode.c` and `gm1_decode.c` are already bounded, explicit-little-endian native implementations. They avoid Sourcehold's SDL Surface/Texture dependencies. Our GM1 decoder covers types 1–7 including tile multipart reconstruction; Sourcehold's GameMap does not load real terrain and its world is debug-only. The current G3 pixel oracle remains the separate pinned MIT Gm1Konverter reference; Sourcehold is an additional cross-check, not an acceptance oracle.
- **Parser-fix CI:** Fast Track run `48072175614` completed SUCCESS on exact predecessor HEAD `b36762f83ba7ab8e261f27a378ab0bfd662c43d7`. SMOKE FIRST, GATE-A BUILD and XENIA Canary jobs all SUCCESS. This verifies the percentile-aware Xenia profile parser correction on that HEAD.
- **Exact XEX evidence:** artifact `16172293885` contains `StrongholdHD.xex`, 811,008 bytes, SHA-256 `1137e7ee039d4cbcb7fd9399114940271ee24e1ea9b6b05fa4e9f330d3fb37df`; XEX2 inspection passed. Xenia artifact `16174566030` confirms the same XEX SHA/size, `TITLE_START` guest marker and Xenia exit 124 (workflow timeout). Its report explicitly sets `gameplay_claim=false`; guest log only reports TITLE_START and crash-handler registration. This is exact-XEX startup-marker evidence, **not gameplay**.
- **Profile boundary:** Xenia exact-XEX job and offscreen profile job succeeded. This does not establish original Stronghold.exe guest execution, full Mission 1, physical Xenon frame rate or console playability.
- **Current-head validation:** Fast Track `48073290025` at HEAD `6afc72049a08871d8f20d6d4419f6a3381bcfee6` remained IN_PROGRESS at last poll; SMOKE FIRST PASS, GATE-A was installing XSDK build dependencies after host tests/static/R101 PASS. A newer run `48074691509` for current journal HEAD `b1234af981da0cb616ed19797e6135a3d2b958b4` was PENDING with no jobs. Do not claim exact-current-HEAD CI.
- **Status:** Sourcehold assessment committed. Parser correction is CI-verified on `b36762f...`; current HEAD build pending. SEH frame fault at `0x0053F3E0`, original startup, gameplay/simulation, controller-to-gameplay, save/load, Russian UI and physical console gates remain OPEN.


## [S0018] 2026-12-08 — PE-backed EH3 handler contract isolates wrong EstablisherFrame
- Locked PE32 SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`; experiment branch `work/stronghold-seh-root-20261208`.
- Second EH3 registration at 0x00544740 uses handler 0x0053F3E0 and scope table 0x00564168; it installs FS:[0] = EBP-0x10. Fault log EBP=0x030FFB58 and FS head=0x030FFB48, so active record is 0x030FFB48.
- Handler 0x0053F3E0 loads its second ABI argument into EBX, reads [EBX+8] and XORs the cookie at 0x0063E8C0. Expected decoded scope table: 0x00564168.
- Observed fault: EIP=0x0053F3E0, EBX=0x0063ECC8. Original PE baseline at 0x0063ECC8+8 is zero; cookie decode yields 0x5945404A and the next dereference faults. 0x0063ECC8 is also used as a static object/sentinel and passed to InterlockedIncrement, not the active registration record.
- **Conclusion:** immediate AV is explained by wrong second handler argument / EstablisherFrame; exact dispatch edge still unresolved.
- **Decision:** no cookie/record-layout or frame-range changes. Instrument source VA, call_sp, four ABI args, FS:[0] and handler-entry stack before first instruction.
- Report: `docs/research/stronghold_hd_seh_handler_53f3e0_contract.md`.


## [S0019] 2026-12-08 — Fast Track predecessor passed; XEX/profile scope explicitly bounded
- **Branch/HEAD before journal commit:** `integration/gamepad-native-v6` / `9ee0188fb96b19943b5b187434e9d96eeca84dae`.
- **Fast Track run 48073290025:** completed SUCCESS on predecessor HEAD `6afc72049a08871d8f20d6d4419f6a3381bcfee6`. SMOKE FIRST, GATE-A BUILD, PREP-RELEASE, XENIA Canary and RELEASE-LOCK jobs SUCCESS. GATE-B private real MAP/full GM1, G3 private pixel comparison and K4 diagnostic were SKIPPED. Milestone contour was SKIPPED; PUBLISH v1.0 was SKIPPED.
- **XEX2 artifact:** `StrongholdHD.xex` = 811,008 bytes, SHA-256 `1137e7ee039d4cbcb7fd9399114940271ee24e1ea9b6b05fa4e9f330d3fb37df`; XEX2 inspection and retail-import check PASS. Distribution artifact contains same XEX/hash.
- **Exact-XEX Xenia check:** report `accepted=true`, exact hash/size matched, guest marker `TITLE_START` observed, but `gameplay_claim=false`; guest log only reports TITLE_START and crash-handler registration. Xenia exited by workflow timeout 124. This is XEX entry/start-marker evidence, not game playability.
- **Offscreen profile:** generated checkerboard diagnostic fixture only. Log says `MISSION1_MAP_ROUTE=UNAVAILABLE`, data/core folders missing, `stronghold.mlb` and `sh.tex` missing, Russian TEX/MLB runtime unavailable. 16 windows, zero >50ms freezes, maximum frame 30,083µs; GPU fence remained pending after all windows. These are Xenia diagnostic fixture measurements, not real-game or Xenon performance.
- **Run 48074981817:** on predecessor HEAD `054f29097feb86010fab9d836dff3e44ed2ee0cc`, SMOKE/GATE-A/PREP-RELEASE succeeded; XENIA Canary was still installing runtime dependencies and RELEASE-LOCK was in progress at last poll.
- **Current-head run 48076241226:** for HEAD `9ee0188fb96b19943b5b187434e9d96eeca84dae`, PENDING with no jobs at last poll.
- **Status:** exact predecessor CI passes; current HEAD still requires its own CI. No release, gameplay, mission-map, localization, physical-console or FPS gate closes.
