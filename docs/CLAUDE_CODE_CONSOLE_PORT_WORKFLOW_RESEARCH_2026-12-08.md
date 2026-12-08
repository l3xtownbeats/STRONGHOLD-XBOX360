# Claude Code workflow for console game ports — research and Stronghold adaptation

**Date:** 2026-12-08  
**Target:** Stronghold HD 1.11 PC x86-32 → Xbox 360 Xenon / XEX2  
**Purpose:** document how public Xbox/PlayStation port projects use Claude Code and other coding agents, and turn the transferable practices into a controlled workflow for this repository.

## Executive summary

Claude Code does not automatically convert a PC game into a console game. The successful examples use it as an engineering orchestrator over real specialist tools: source search, Ghidra/Hopper/IDA, custom binary parsers, static recompilers, platform SDKs, deterministic PC harnesses, CI, and—finally—real hardware.

The recurring pattern is:

1. identify and hash-lock the exact original executable/data version;
2. map the architecture, code paths, imports, callbacks, assets and hardware boundary;
3. choose the correct porting method (source port, static recompilation, managed-code AOT, or reimplementation);
4. implement only one subsystem or vertical slice at a time;
5. run deterministic host tests and compare against the original;
6. fix the first evidenced blocker rather than adding broad stubs;
7. build the console XEX and validate on real hardware;
8. use logs, replay files, screenshots and measurements as the acceptance evidence;
9. keep durable project memory and repeatable agent procedures in the repository.

This is the workflow to adopt for Stronghold. It does **not** make the current XEX playable by itself; the current gates still define the actual work.

## 1. What Claude Code contributes

Anthropic describes Claude Code's operating loop as **gather context → take action → verify**, repeating as new tool results arrive. It operates through the terminal and project files, and can call skills, MCP servers, hooks and subagents. A model's answer is not the final authority: the build/test command and its observed result are. See the [Claude Code architecture](https://code.claude.com/docs/en/how-claude-code-works) and [best practices](https://code.claude.com/docs/en/best-practices).

For reverse engineering and console ports, that maps to:

- **Context:** repository instructions, current gate ledger, exact executable hash, original binary analysis, source/format docs, old crash reports, upstream examples.
- **Action:** run parsers and disassemblers, write a bounded analysis script, implement a HLE/renderer function, add a test, build a host/XEX target.
- **Verification:** compare the exact input/output, execute a deterministic test, scan the XEX, run the smoke test, check CI logs, and obtain a real console log where the gate requires it.

The agent is useful when it can call a tool that produces inspectable evidence. It is not a substitute for the tool. A natural-language guess about an x86 instruction, XEX import, shader or kernel call is weaker than a decoded byte sequence, a small executable probe, or an observed hardware result.

### Use the appropriate Claude Code extension

| Mechanism | Appropriate job in a console port | Stronghold example |
|---|---|---|
| `CLAUDE.md` | Small, persistent project rules and current architecture boundaries | Always read `gates.status`; never promote a gate on compile-only evidence |
| Skills | Repeatable multi-step specialist procedures loaded only when needed | PE32 control-flow audit, Win32/SEH audit, Xenos rendering, release evidence audit |
| MCP | Bridge to tools that do the actual work | Ghidra MCP / REA native-binary analysis, GitHub CI, issue tracker |
| Subagents | Independent, bounded investigations with their own context and limited tools | Read-only analysis of a particular set of indirect CALL sites |
| Worktrees | Isolate concurrent source changes and build outputs | One worktree for the call-flow lane, another for DirectDraw; no shared generated output |
| Hooks / CI | Deterministically enforce rules the model might forget | Run unit tests after edit; block a commit with game-derived files or stale generated artifacts |

Anthropic explicitly distinguishes natural-language instructions (which the model can interpret imperfectly) from deterministic controls such as hooks, deny rules, tests and CI. A release rule that must never be violated belongs in an enforced check, not only in a prompt.

## 2. What actual console-port repositories do

### 2.1 Xbox 360 examples with Claude-oriented project instructions

**Crab360** is a particularly useful case because its repository contains a root `CLAUDE.md` written specifically for Claude Code. It directs every session to read the current status, xSDK migration plan, porting rules and architecture before changing code. It defines:

- an explicit Windows host build as the daily development oracle;
- an xSDK/XEX build in WSL as the console lane;
- a hardware test at named milestones;
- strict big-endian data rules;
- a rule to reimplement behaviour cleanly rather than paste decompiled code;
- component registration/link checks;
- no background agents/forks unless approved and no push unless explicitly requested;
- a source/data-derived audit that counts reachable methods, behaviour differences, unread serialized fields, unhandled data classes and per-content coverage.

Its `docs/AUDIT.md` is important: finding a matching method name does not prove that the method is behaviourally complete. The audit compares the original method's calls/field accesses with the port, and reports what still differs. The final acceptance remains a runtime test.

Sources: [Crab360 CLAUDE.md](https://github.com/dougieprishpreed/crab360/blob/main/CLAUDE.md), [DESIGN.md](https://github.com/dougieprishpreed/crab360/blob/main/docs/DESIGN.md), [PORTING.md](https://github.com/dougieprishpreed/crab360/blob/main/docs/PORTING.md), [AUDIT.md](https://github.com/dougieprishpreed/crab360/blob/main/docs/AUDIT.md).

**xSDK** also has a root `CLAUDE.md`. It tells the agent to read the SDK's scope and code guidelines, agree on feature scope before implementation, and ground claims about the kernel, XEX and Xenos in public reverse-engineering sources or hardware results. It specifically warns that Xenia can silently skip unsupported PPC instructions and that Xenia smoke checks cannot prove real console behaviour.

Source: [xenosworks/xsdk CLAUDE.md](https://github.com/xenosworks/xsdk/blob/main/CLAUDE.md).

These are practical examples of the project brain: a short instruction file tells the agent where the real specification, status, tests and safety boundaries live.

### 2.2 Agent handoff and resumability in the other Xbox ports

**Spire360** has developer instructions written so a person or AI agent can follow each build step. Its documented pipeline separates original game logic from the newly implemented presentation engine, then turns the build into a folder for the console. It keeps PC headless tools, deterministic input/replay, logs and explicit stage failures.

**Clover360** keeps a long handoff document with a resumable state: commands for each stage, which generated outputs exist, which engine modules are implemented, how to drive a scripted path, what remains incomplete and the exact next action. That is more useful across long porting sessions than relying on chat history alone.

**Isaac360** documents a direct PC x86 → PowerPC static-recompilation method. It has separate tools for function analysis, translation, indirect-path auditing and register-flow/liveness analysis. It builds a host version and a console version from the same translation model. This is the closest family of tools to Stronghold's selected route, though its target PE and relocation assumptions differ.

**CTR360** is a different direction (PS1 decompilation/source → Xbox 360), but provides a strong example of keeping platform-neutral game logic and replacing the platform layer, with an offline data cooker that handles little-endian assets before the big-endian Xenon runtime sees them.

Sources: [Spire360](https://github.com/dougieprishpreed/spire360), [Clover360 handoff](https://github.com/dougieprishpreed/clover360/blob/main/notes/HANDOFF.md), [Isaac360](https://github.com/dougieprishpreed/isaac360), [CTR360 port plan](https://github.com/dougieprishpreed/ctr360/blob/main/docs/PORT_360.md).

### 2.3 PlayStation port-agent kits and what transfers

Two public agent kits illustrate the same division of work:

- [console-skill](https://github.com/Jakeschincariol/console-skill) defines 11 specialist skills for a PS2 → PC workflow: reverse engineering, backend/HLE, graphics, sound, controller, physics, levels, saves, tests, packaging and mods. It uses a persistent state file and routes each blocker to the skill owning that subsystem.
- [universal-ps2-recompiler](https://github.com/SandstoneDev/universal-ps2-recompiler) is a Claude Code/agent kit for PS2 → PSP on top of PS2RC. It separates the agent kit from the recompiler engine, pins the engine revision, hashes the original boot program, creates a per-game pack, keeps generated game-derived output local, and requires host deterministic gates before handheld hardware acceptance.

These are not Xbox 360 ports and the direction is not PC → console. Their transferable contribution is the orchestration pattern: small specialist skills, one shared state ledger, a strict phase workflow, explicit exit criteria and no unverified gate promotion.

### 2.4 PS4 native PC ports: the reverse-engineering pattern

The public `ps4_core` project family is a useful PlayStation example of using a shared loader, import/HLE layer and GPU backend across multiple game ports. That work runs PS4 code on PC, not PC code on PS4. The architecture is therefore directionally different from Stronghold, but its separation of loader, system libraries, graphics driver and game-specific patches is a useful model.

For binary inspection, [REA](https://github.com/cognaclee/REA) connects an agent through MCP to tools such as Ghidra, Hopper or IDA and returns pseudocode, assembly, strings, symbols, call references and supporting evidence. The agent can then explain the code and write tests/implementations. It does not replace the disassembler, and the analysis is still constrained by the exact target binary and the functions the tool can decode.

A published walkthrough by a PS4 port developer describes using Claude Code to review public source projects, study a proposed architecture before coding, then work through implementation and logs. Treat creator-reported claims as their report, not independent technical verification.

Sources: [ps4_core](https://github.com/HayatoG/ps4_core), [REA](https://github.com/cognaclee/REA), [Claude Code porting workflow walkthrough](https://www.youtube.com/@hayatog-dev).

## 3. The practical porting loop used by these projects

### Step A — Fingerprint and classify

Before code changes, establish exact inputs:
- executable hash, file size, PE/ELF architecture, preferred base and entry;
- imports, relocations, TLS/exception metadata, sections, resource versions and data archive hashes;
- original game version and matching asset set;
- target CPU, endianness, ABI, memory, GPU, audio and storage assumptions.

A different revision is a different target until a byte-verified normalization is proved. Addresses, generated translation and test vectors are not portable across executable hashes.

### Step B — Decide the porting method

Use the least costly method that preserves behaviour:

| Available source | Preferred method |
|---|---|
| Reconstructed/maintained C or C++ game source | Native source port; preserve game logic and replace platform services |
| Native x86 binary without usable source | Static recompilation plus an explicit guest ABI/runtime |
| Unity/C# or another managed game | AOT/static managed-code pipeline plus the engine/platform services it needs |
| Small scripting game | Reimplement the narrow script/runtime API and port its data |
| No reusable code or translation path | Reimplement only after a scoped feasibility prototype |

Stronghold is native x86-32 PE32; the current project already chose PCRecomp plus Xenon runtime. A Unity/C# AOT design or a Lua engine port is not a replacement for this binary path.

### Step C — Build an evidence-backed function map

Do not ask the agent to “decompile the whole game” as one prompt. Give it bounded tasks:
- imports and calling conventions;
- direct and indirect calls;
- vtables and callback tables;
- jump tables and their bounds;
- exception handlers and cold continuations;
- address-taken functions and constructor tables;
- function starts, aliases, interior-code pointers and invalid candidates.

Every candidate must carry the source VA, instruction/data bytes, reason for classification, owner function, exact executable hash and confidence. Keep unknown/conflicting paths visible; do not convert them to a guessed dispatch target.

### Step D — Define the runtime contract

Create a table per API family: exact ABI, stack/register use, ownership, side effects, callback/re-entrancy, error semantics, threading and timing. Implement the smallest high-value path first. A function name being present or a stub returning zero is not proof of correct semantics.

### Step E — Host oracle and deterministic replay

Build a PC-side reference harness from the same translated logic. Drive it with repeatable inputs and fixed virtual/simulation time. Save:
- input event trace;
- game state checkpoints;
- registers/stack and selected memory snapshots for function tests;
- screen/frame hashes or captures;
- file/audio/input/save events;
- a build/source/executable hash manifest.

Compare the original PC behaviour with the host translation at the first divergence. The earlier the mismatch is found, the fewer later symptoms it can cause.

### Step F — Fix the first blocker, not all blockers at once

Use strict failures. For each stop:
1. record the exact message/address/stack or stage;
2. identify which layer owns it;
3. inspect the original behaviour;
4. select one change in one layer;
5. add a test that would fail without the fix;
6. run build and regression checks;
7. update the state ledger.

Temporary bypasses are experiments only. They must be named, logged, disabled by default and removed before a production gate. Stop after repeated identical failures without new evidence and switch to a reference run or a different probe.

### Step G — Separate the acceptance gates

A compile is only a compile. Keep separate evidence for:
- static analysis and translation;
- host functional execution;
- original game loop;
- valid first rendered frame;
- input;
- audio;
- storage/save/load;
- complete gameplay/campaign paths;
- physical console operation and soak;
- final packaging/install.

Emulators are often useful for quick smoke tests, but a console-specific kernel/GPU feature needs the hardware that owns it. The xSDK docs specifically state where Xenia differs from its real-console results.

## 4. How to parallelize without corrupting a long port

Anthropic recommends subagents for bounded side investigations that would otherwise fill the main context with search output or logs. Each subagent has its own context and can have restricted tools. Concurrent source changes should be isolated, not written to the same working tree or build directory.

For a console port:
- **Lead agent:** owns architecture, gate ledger, shared headers, source-lock decisions, integration and release.
- **Recon agent:** read-only PE analysis, imports, address-taking, call-flow, jump-table and EH evidence.
- **Runtime agent:** one ABI/HLE family at a time, in a dedicated worktree.
- **Graphics agent:** renderer/DirectDraw/Xenos path, its own probes and frame evidence.
- **Assets agent:** MAP/GM1/data converter audits, no modification of shared runtime code.
- **Test/evidence agent:** read-only audit of logs, hashes, CI, regressions and missing acceptance evidence.

Every lane returns a short report with:
- scope and exact source revision;
- files read/changed;
- commands run and exit codes;
- tests that passed/failed;
- evidence references and remaining unknowns;
- exact resume point.

The lead agent is the only one that integrates shared interfaces or changes the global gate ledger. Subagents do not independently publish, deploy to a console, overwrite each other's build outputs or mark gates PASS. This matches the explicit lead/specialist/resume-point pattern in the public `universal-ps2-recompiler` agent kit and the isolation guidance in Claude Code's subagent documentation.

## 5. Stronghold-specific Claude Code workflow

### Persistent project brain

The root `CLAUDE.md` should stay short. It should tell a new session to read, in this order:
1. `PORTING_STATUS_XBOX360.md`;
2. `gates.status`;
3. `SOURCE_LOCK.json`;
4. the narrow audit for the current gate;
5. the build workflow for the exact target.

The durable status file should record only facts and resume points, not unbounded chat history. `gates.status` remains the machine-readable source of truth for acceptance. A separate skills file should carry each long procedure.

### Recommended specialist skills

| Skill / agent | Scope | Initial work item |
|---|---|---|
| `stronghold-recon` | Read-only PE/hash/section/import/function evidence | Confirm source hash and produce bounded candidates, not guessed targets |
| `stronghold-control-flow` | Register-indirect CALL, indexed JMP, address-taken function closure | Reduce the G1 unresolved list with exact source-byte evidence |
| `stronghold-abi-seh` | guest x86 ABI, CRT, TLS, Win32 exception model | Compare 1.11 EH metadata to current EH3 audit; specify the RtlUnwind/RaiseException behaviour tests |
| `stronghold-render` | DirectDraw surface, display formats, texture upload and Xenos present | A minimal real game-owned surface to Xenos frame path with stride/format proof |
| `stronghold-assets` | MAP/GM1/terrain resource parsing, converter and source editor experiment evidence | Keep G2's editor-pair protocol separate from corpus scans |
| `stronghold-services` | input, audio, storage, saves, media | Implement one API family with exact ABI tests |
| `stronghold-acceptance` | Read-only logs/build/test/package review | Reject unsupported PASS claims and identify the next missing evidence |

### First wave of bounded tasks

1. **G1 control-flow audit:** no generated code edits; produce site-by-site classification and byte provenance for unresolved indirect calls and the ten jump-table bases.
2. **G4 ABI/SEH audit:** read the actual 1.11 source and EH metadata. Deliver a semantic contract and test vectors before changing runtime code.
3. **G5 render spike:** identify the lowest reliable surface boundary. Do not attempt a full renderer rewrite before proving a single game-generated frame.
4. **G2 data evidence:** prepare the parser/comparator tooling and capture schema, but wait for authentic editor-created pairs. No synthetic evidence promotion.
5. **G6–G10 services:** inventory current stubs and create independent tests for input, sound, files/saves, mission and long-run paths.

All of these can research in parallel. Source-changing lanes should be parallel only when files and build folders are isolated. The lead integrates each completed slice and updates the ledger.

## 6. Current Stronghold status — checked 2026-12-08

The current `gates.status` remains fail-closed:

| Gate | Current status | What is actually missing |
|---|---|---|
| G1 | partial | 647 indirect CALL sites remain in the 1,586-function closure; ten indexed-jump bases and a 3.59% `.text` gap |
| G2 | pending | authentic original-editor MAP pairs, screenshots, comparator CSVs, held-out evidence and per-map verdicts |
| G3 | partial | static/direct-call compilation and link are not yet production-linked/differentially accepted |
| G4 | partial | original PE entry → CRT → WinMain is not runtime-proven |
| G5 | partial | 15-second Xenia process survival only; no original game loop, 10-minute soak or PC-reference differential replay |
| G5b | pending | gate-specific evidence absent |
| G6–G10 | pending | resource/gameplay services, input/audio/save/campaign and console validation still incomplete |
| G11–G12 | pending | no downloadable JTAG release, physical Aurora install/launch evidence or GOD package |

`release_lock.final_release_allowed=false`. The current evidence is in `gates.status`; the report must not infer stronger completion from old builds or documentation changes.

The G2 dependency is special: GitHub research cannot manufacture a controlled change made in the original map editor. The owner must provide genuine before/after MAPs and screenshots for the declared experiment, or run the experiment on the authorized original installation.

### Source-locked PE constraints

The selected Stronghold 1.11 executable is an x86-32 PE32 with no base relocation directory. The Android Stronghold reference project `phys-winner/pc_decomp_strhld` targets a different 4,755,456-byte Russian GOG HD 1.41 executable. Its generated code, VAs, seeds, import identities and normalization deltas must not be copied. Its transferable methods are candidate-root discovery, bounded jump tables, structured EH/funclet closure and original-code function testing.

## 7. Recommended rules for Claude Code in this repository

- Begin every session with the current status and gate ledger; don't trust old context over current files.
- Read-only research first; state the exact file/revision/hash and the question each tool answers.
- Never edit generated/recompiled code or binary inputs to “make the test pass”.
- A candidate function pointer is not a function until its boundary/ownership/calling convention is proved.
- Unsupported instructions and APIs fail closed. No silent no-op for a semantic requirement.
- A temporary test bypass is never production acceptance.
- Never mark a gate PASS without the evidence named in its acceptance contract.
- Don't push, publish, package or deploy without an explicit user-authorized operation.
- Keep game-derived executable/data outputs local. Public commits contain generic tooling, documentation and tests only.
- Each change has a reproducible test and a report with a resume point.

## 8. Sources

### Claude Code agent mechanics
- https://code.claude.com/docs/en/how-claude-code-works
- https://code.claude.com/docs/en/best-practices
- https://code.claude.com/docs/en/sub-agents

### Actual Xbox 360 port repositories
- https://github.com/dougieprishpreed/crab360/blob/main/CLAUDE.md
- https://github.com/dougieprishpreed/crab360/blob/main/docs/AUDIT.md
- https://github.com/dougieprishpreed/spire360/blob/main/docs/DEVELOPING.md
- https://github.com/dougieprishpreed/clover360/blob/main/notes/HANDOFF.md
- https://github.com/dougieprishpreed/isaac360
- https://github.com/dougieprishpreed/ctr360/blob/main/docs/PORT_360.md
- https://github.com/xenosworks/xsdk/blob/main/CLAUDE.md

### PlayStation and agent reverse-engineering references
- https://github.com/Jakeschincariol/console-skill
- https://github.com/SandstoneDev/universal-ps2-recompiler
- https://github.com/HayatoG/ps4_core
- https://github.com/cognaclee/REA

**Bottom line:** the useful “Claude Code porting trick” is not a giant prompt or a swarm of agents. It is a small persistent project brain, evidence-producing reverse-engineering tools, narrowly scoped specialist workflows, deterministic tests, a fail-closed gate ledger, and one integration owner. Stronghold already has much of the technical analysis machinery; the next gain is to organise its remaining control-flow, SEH, renderer and gameplay work around that repeatable agent workflow.
