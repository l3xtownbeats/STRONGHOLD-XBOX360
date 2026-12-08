# Stronghold HD → Xbox 360

This repository ports one exact Stronghold HD PC executable to Xbox 360 Xenon.

## Start every session here

1. Read `PORTING_STATUS_XBOX360.md` for current state and resume point.
2. Read `gates.status`; it is the machine-readable acceptance source of truth.
3. Read `SOURCE_LOCK.json` before using any executable, data, generated translation or address.
4. Read the audit/plan for the gate being worked on. Do not rediscover the entire repository when one subsystem is in scope.
5. Check `git status` and the latest workflow evidence before changing files.

The current machine-readable ledger is fail-closed. Compile/link success, a static scan, XEX structural inspection or a short Xenia process-survival test does not prove gameplay or close a gate.

## Architecture decision

Keep the existing source-hash-pinned PCRecomp + bounded x86 guest runtime + xSDK/XEX2 + Xenos architecture.

- Guest: original Stronghold HD 1.11 PE32 / x86-32.
- Target: Xenon PowerPC big-endian, XEX2, retail kernel on RGH/JTAG.
- Platform: xSDK; GPU path through the existing Xenos backend.
- Preserve the original game logic where it can be translated and prove semantics at the ABI boundary.

Do not switch to XNA, libxenon ELF, Unity/WASM, Lua reimplementation or a different Stronghold executable without a source-locked technical proposal and explicit approval. The Android `pc_decomp_strhld` project uses another Stronghold executable hash/version: its VAs, seeds, generated code and import assumptions are not reusable.

## Working method

Use the sequence:

`observe → locate layer → inspect original behaviour → propose one minimal change → add/extend test → build → run → compare → record evidence`.

For each issue, name the exact gate, source hash, function/address, owning subsystem, expected behaviour, changed file and regression test. Keep unknown/conflicting control-flow paths visible. A pointer-shaped DWORD is a candidate, not a proven function. Jump-table bounds, function starts, ABI and exception metadata need byte-level evidence.

Never replace a semantic failure with a silent no-op. A temporary bypass must be named, explicit, disabled by default, logged as temporary and removed before a production gate.

## Parallel work

The lead session owns architecture, shared interfaces, `gates.status`, `PORTING_STATUS_XBOX360.md`, integration, release and hardware deployment.

Parallel agents may perform independent, read-only research or work in isolated git worktrees with separate build/output directories. Each task must state:
- exact scope and source revision;
- allowed files and forbidden files;
- commands/tests to run;
- required evidence and output format;
- what remains unresolved and the exact resume point.

Do not let workers edit shared headers, global gate files or one another's build outputs. The lead reviews diffs and merges one bounded change at a time. Never push, publish, package or deploy without explicit user authorization.

## Verification hierarchy

1. Unit/host tests for instruction, ABI, memory and parser semantics.
2. Exact original-function or PC-reference differential tests where feasible.
3. Static analysis and target compilation.
4. XEX2 structural/import/section checks.
5. Xenia only for a bounded crash/smoke check where the selected XEX/backend is known to be supported. A process staying alive is not a game boot.
6. Physical RGH/JTAG test and user-returned logs/screenshots for console-only claims.
7. Gate-specific soak/replay/package tests.

Each claim in a status file must point to an actual run, test output, immutable hash or physical-console evidence. Do not promote gate status because a document was edited.

## Source and data integrity

- Treat `SOURCE_LOCK.json` and `gates.status` as evidence contracts.
- Do not use another game's or another Stronghold revision's addresses, data tables or generated code as if they were this executable.
- Keep original game assets, generated game code and private release payloads out of public commits and logs.
- Do not infer missing MAP editor evidence from synthetic data, unrelated map formats or repository searches.
- Do not edit generated outputs when their source/configuration is the correct change point.
- Preserve exact hashes and minimal diffs for any binary or archive processing.

## Research and specialist procedures

For Claude Code-specific methods and the proposed specialist lanes, read:
`docs/CLAUDE_CODE_CONSOLE_PORT_WORKFLOW_RESEARCH_2026-12-08.md`.

For PC→Xenon engineering prior art, read:
`docs/XBOX360_PC_TO_XENON_PORTING_PRIOR_ART_RESEARCH_2026-12-08.md`.

For the Android Stronghold recompilation comparison, read:
`docs/PC_DECOMP_STRHLD_ANDROID_ARM64_REFERENCE_AUDIT_2026-12-08.md`.

Keep this file short. Put long procedures in specialist skills and gate-specific design notes.
