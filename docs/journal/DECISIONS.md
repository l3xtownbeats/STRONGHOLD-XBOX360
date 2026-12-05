# DECISIONS — append-only

## d0001 — 2026-12-05 — W01 artifact identity [DECIDED]
- **Question:** Which build output can satisfy W01?
- **Decision:** Only GATE-A output StrongholdHD.xex, built from the exact current branch HEAD and uploaded as a non-empty XEX2 artifact, is eligible. Xenia must consume that exact artifact and record its SHA-256.
- **Reason:** K4 is a controller-only diagnostic XEX; historical REV.91 packages and host-test binaries are not the current Stronghold HD executable.
- **Review condition:** Only if the workflow's documented artifact contract changes and source/HEAD identity remains verifiable.

## d0002 — 2026-12-05 — No gate bypass [DECIDED]
- **Decision:** A green asset-stage or K4 diagnostic build cannot substitute for GATE-A + Stronghold XEX2 + Xenia Canary on one exact HEAD.
- **Reason:** These gates prove different layers.
- **Review condition:** None; this is W01 acceptance.

## d0003 — 2026-12-05 — Minimal CI-unblocking fixes [DECIDED]
- **Decision:** A source change outside the immediate runtime critical path may be fixed only when it blocks the required W01 CI path; use the smallest type-correct change and keep its existing regression test.
- **Reason:** The atlas commit introduced a GCC -Werror failure from comparing a uint16_t field with UINT32_MAX. The check was impossible; removing it preserves the field's actual range and unblocks validation.
- **Review condition:** Revisit if the source field width or registry format changes.


## d0004 — 2026-12-05 — No fake RaiseException/RtlUnwind success [DECIDED]
- **Question:** Should the two remaining Kernel32 exception imports receive minimal success-return handlers to improve import coverage?
- **Decision:** No. Keep both unresolved until W03 provides guest TIB/FS:[0], exception record/context, frame search/unwind, and execution of verified guest handlers.
- **Reason:** the locked EXE has concrete MSVC exception paths and FS:[0] registration code; returning success without unwinding guest frames would corrupt guest control flow.
- **Review condition:** Revisit after W03's nested-frame and unwind regression suite passes.


## d0005 — 2026-12-06 — Registry policy must count GDI32 exports [DECIDED]
- **Question:** Should the Fast Track policy matcher keep counting only Kernel32/User32/DirectDraw rows, or enumerate all callback families in the registry?
- **Decision:** Include the GDI32 handler namespace in the registry row matcher.
- **Reason:** the real registry contains 143 rows, including GDI32!GetDeviceCaps, and the header declares 143. The previous matcher counted 142 and failed the workflow despite a correct runtime table.
- **Review condition:** Revisit only if the registry gains or changes a callback namespace; matcher and declared cardinality must remain consistent.


## d0005 — 2026-12-06 — Count every registry callback family [DECIDED]
- **Decision:** include the GDI32 handler namespace in policy registry-row matching.
- **Reason:** real registry/header count is 143; excluding GDI32!GetDeviceCaps counted only 142.
- **Review:** if registry families change, keep matcher cardinality synchronized.

## d0006 — 2026-12-06 — Fast Track v4 source-branch concurrency [DECIDED]
- **Decision:** use `stronghold-fast-track-v4-${{ github.head_ref || github.ref_name }}`.
- **Reason:** push and PR merge refs differ for one source branch; this expression shares a group for both events. The v4 namespace bypasses stale v3 slots.
- **Safety:** keep `cancel-in-progress: false`; do not cancel previously running evidence jobs or force-update branch refs.
- **Review:** revisit if a dedicated cache-warming/reusable build workflow replaces the current arrangement.

## d0007 — 2026-12-06 — Direct guest-memory dependency in FS test [DECIDED]
- **Decision:** include guest_memory.h directly in test_recomp_cpu.c.
- **Reason:** recomp_cpu.h intentionally forward-declares StrongholdGuestMemory; the test instantiates the complete structure and calls its API.

## d0008 — 2026-12-06 — TIB fixture must include one full page [DECIDED]
- **Decision:** the runtime attachment fixture uses a 0x4000-byte arena.
- **Reason:** the NT_TIB is 0x1000 bytes and must be allocated in bounded guest memory; a 128-byte arena was invalid for this test path.
- **Review:** only change if the test stops attaching a CPU/TIB or tests a deliberate allocation-failure path.


## d0009 — 2026-12-06 — QEMU PPC is not an XEX2 acceptance emulator [DECIDED]
- **Question:** Should qemu-ppc be counted as a W01 execution test for the Xbox 360 XEX2?
- **Decision:** No. qemu-ppc may be used only for a separate PowerPC Linux ELF smoke test when that binary and its Linux ABI are the explicit target. It is not an Xbox 360 XEX2/Xenon/Xenos runtime test.
- **Reason:** W01 acceptance requires GATE-A's real XEX2 artifact and Xenia Canary execution of the exact artifact; a generic PPC Linux user-mode or machine emulation run does not validate Xbox kernel imports, XEX2 loading or Xenos presentation.
- **Review condition:** Revisit only if a QEMU target explicitly models the required Xbox 360 machine/kernel/XEX environment; otherwise use Xenia for host-side XEX execution.


## d0010 — 2026-12-06 — K4 diagnostic is not part of W01 [DECIDED]
- **Question:** Should the optional K4 XSDK/SDL controller diagnostic share the mandatory W01 Fast Track workflow lock?
- **Decision:** K4 runs only when manually dispatched with run_k4_diagnostic=true; default is false. W01 push/PR runs skip K4.
- **Reason:** K4 is a separate controller probe, not part of GATE-A → StrongholdHD.xex → Xenia acceptance. Keeping a 60-minute compiler lane in the workflow-wide source-branch lock can block W01 after GATE-A has already terminated.
- **Safety:** no existing evidence run is cancelled; keep cancel-in-progress=false. K4 remains available for explicit manual diagnostics.
- **Review condition:** revisit if K4 is moved to a dedicated independent workflow.


## d0011 — 2026-12-06 — Match shell source tokens as written [DECIDED]
- **Decision:** the terrain-atlas policy test must match unquoted source paths because the workflow compiles them unquoted.
- **Reason:** policy checks should validate the actual build command, not require a cosmetic YAML quoting style.
- **Review condition:** if commands move to a helper script, validate the helper invocation and its sources instead.


## d0012 — 2026-12-06 — Asset-stage matcher mirrors shell tokens [DECIDED]
- **Decision:** match the unquoted terrain-atlas source/test spellings in asset_workflow.
- **Reason:** the actual shell commands are authoritative; path quote style in YAML is not a separate contract.


## d0013 — 2026-12-06 — Source/test path tokens mirror workflow [DECIDED]
- **Decision:** x87 Asset-stage assertion keeps x87.c quoted as a path-filter item, but matches test_x87.c unquoted in the build command.
- **Reason:** policy should reflect actual YAML path-list and shell-token forms independently.


## d0014 — 2026-12-06 — Select audio leaf compile command by final filename occurrence [DECIDED]
- **Decision:** use rsplit rather than split when extracting the audio leaf compiler block.
- **Reason:** the filename also occurs earlier in each workflow path-filter list; the final occurrence is the GCC command input.
- **Review:** replace text slicing with parsed YAML/shell command structure if this style of policy grows.


## d0015 — 2026-12-06 — Single GNU find newline escape [DECIDED]
- **Decision:** both Xenia profile and exact-XEX file listings use a single backslash-n in GNU find `-printf`.
- **Reason:** one backslash produces a newline; doubled backslashes violate the shell escape policy and print a literal slash-n.


## d0017 — 2026-12-06 — Generated Xenon lifter must match deterministic patch [DECIDED]
- **Decision:** `lift32_cpu_xenon.py` is the exact output of `patch_pcrecomp_lifter_for_xenon.py` applied to vendored `lift32_cpu.py`.
- **Reason:** freshness must be reproducible; hand-edited generated output is not a stable build input.
- **Review:** update generated output only by rerunning the committed patch script when the source/replacement contract changes.


## d0018 — 2026-12-06 — Generator owns the wr64 emitted quote [DECIDED]
- **Decision:** fix the deterministic generator replacement itself rather than removing the valid closing quote from the generated lifter.
- **Reason:** output must remain valid Python and exactly reproducible by the committed patch script.


## d0019 — 2026-12-06 — Match temporary executable names as shell tokens [DECIDED]
- **Decision:** policy checks temporary executable paths using the exact spelling in the shell command, without requiring quotes that the workflow does not use.
- **Reason:** quote style is not part of executable identity; exact tokens are.


## d0020 — 2026-12-06 — Scene-store executable paths mirror shell tokens [DECIDED]
- **Decision:** both Fast Track and Asset-stage scene-store assertions match the unquoted temporary executable paths in their shell commands.
- **Reason:** policy validates command tokens, not optional quote style.


## d0021 — 2026-12-06 — Policy source files are loaded before use [DECIDED]
- **Decision:** main_source and cmake_source are read during initial policy setup, before any assertions consume them.
- **Reason:** Python executes top-to-bottom; assertions should not depend on declarations that occur later in the same module.
- **Review:** when adding source-backed assertions, declare the source read before the first assertion.


## d0023 — 2026-12-06 — GATE-A checks out and installs pcrecomp requirements [DECIDED]
- **Decision:** the GATE-A build job includes `tools/requirements-pcrecomp.txt` in sparse-checkout and installs it before the Xenon lifter selftest.
- **Reason:** the lifter imports Capstone; the dependency list already exists in the repository but was unavailable to this job.


## d0024 — 2026-12-06 — x87 selftest operands must be actual opcode bytes [DECIDED]
- **Decision:** selftest uses Python bytes literals with one backslash per `\xNN` escape.
- **Reason:** two source backslashes produce printable backslash-x characters; Capstone then never sees the intended x86 instruction.
- **Review:** retain byte-level smoke cases for every x87 instruction helper introduced into the emitter.


## d0025 — 2026-12-06 — paths.yaml mirrors workflow sparse-checkout exactly [DECIDED]
- **Decision:** each checkout entry in paths.yaml must exactly match its corresponding Actions sparse-checkout list, including ordering.
- **Reason:** verify_checkout_manifest.py performs exact ordered-list comparison, not set comparison.
- **Review:** update the manifest whenever a workflow sparse-checkout block changes.


## d0025 — 2026-12-06 — Keep XEX artifact identity separate from guest-game execution [DECIDED]
- **Question:** Does a valid XEX2 named `StrongholdHD.xex` prove that the original PC Stronghold HD executable is running?
- **Decision:** No. Until the production target links the PE32 loader, import/HLE runtime and verified lifted entry-point/control-flow path, `StrongholdHD.xex` is reported only as the native diagnostic XEX2 artifact. Do not mark original-game execution complete from filename, byte identity or Xenia process launch alone.
- **Reason:** current CMake copies `StrongholdXbox360.xex`; `stronghold_pe32_bootstrap_step` dispatches only registered lifted functions, and the locked PE entry point `0x005394D4` is not present in the current lift registry.
- **Review condition:** revise only after a real entry-rooted lift is registered, all required imports resolve, and Xenia/console logs prove guest execution.


## d0042 — [DECIDED] Pin the actual HD PE32 payload hash separately from its RAR container
- **Question:** the master prompt labels `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` as the `Stronghold.exe` SHA-256.
- **Decision:** retain that digest for the source archive `Stronghold HD.rar` (132,672,590 bytes); use `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` for the extracted `Stronghold.exe` (2,787,616 bytes).
- **Evidence:** full archive extraction; extracted PE hash matches the conversation source file exactly.
- **Reason:** container and payload hashes must not be conflated; the PE32 identity gate must hash the executable bytes.
- **Revisit if:** user supplies a different HD executable or an updated archive with a different payload hash.


## d0026 — 2026-12-06 — Scope GM1 diagnostic helpers to their owning XEX targets [DECIDED]
- **Question:** the shared main.c is compiled for the normal title, K2/K3 diagnostic titles and the Xenia profile; should every GM1 helper remain visible in every target?
- **Decision:** compile the live tileset loader only for K2, compile the registry audit only for the normal title, and only declare/reset StrongholdMapWorld state in targets that pass it to the MAP preview loader. Publish STRONGHOLD_PLATFORM_PATH_BYTES in platform_file.h so callers use the platform's actual bounded path capacity.
- **Reason:** keep -Wall -Wextra -Werror clean without fake calls or dead references; keep path sizing single-sourced at the platform boundary. No target's intended runtime branch is changed.
- **Review:** update each guard alongside its owning call site whenever target-specific main.c branches change.


## d0043 — 2026-12-06 — Match file adapter and test fake to pinned XSDK scalar ABI [DECIDED]
- **Question:** should the platform file adapter use Win32 LARGE_INTEGER wrappers or the actual pinned XSDK declarations?
- **Decision:** use the pinned XSDK ABI exactly: file metadata and NtReadFile/NtWriteFile byte offsets are uint64_t scalars/pointers. The fake XSDK header and Nt* test mocks must use the same declarations; no LARGE_INTEGER compatibility shim.
- **Reason:** the XSDK compiler diagnosed LARGE_INTEGER as undefined, .QuadPart as invalid, and the byte-offset parameter as const uint64_t *. The previous fake shim concealed a type/layout mismatch and left invalid member access in tests.
- **Bounds:** preserve the signed 64-bit file-offset ceiling and reject oversized host size_t requests only where size_t can exceed the XDK's uint32_t I/O length.
- **Revisit if:** the pinned XSDK revision or its kernel.h declarations change.
