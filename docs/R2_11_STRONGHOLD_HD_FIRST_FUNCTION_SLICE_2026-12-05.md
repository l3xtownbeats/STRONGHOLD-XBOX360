# R2.11 — First Stronghold HD function slice (2026-12-05)

## Input lock

- Executable: `Stronghold.exe`
- Size: 2,787,616 bytes
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- PE32/i386 image base: `0x00400000`
- Entry point: `0x005394D4`
- Code section: VA `0x00401000`, size `0x1507B6`

## Entry-rooted control-flow probe

Using GNU objdump 2.44 against the locked binary:

| Probe | Result |
|---|---:|
| Linear-sweep instruction records | 399,995 |
| Linear-sweep unique direct-call targets | 2,576 |
| Linear-sweep direct-call edges | 17,557 |
| Entry-rooted reachable instruction records | 16,324 |
| Entry-rooted unique direct-call targets | 316 |
| Entry-rooted direct-call edges | 1,034 |
| Entry-rooted indirect-jump terminators | 28 |

These are candidate/control-flow counts, not a symbol table or verified function boundaries. Linear disassembly can decode embedded data as instructions; indirect calls, jump tables, exception handlers and tail calls require further analysis. The 28 indirect-jump terminators are a material gap in the current call graph.

## First manually translated function: `sub_53D6FC`

| Property | Value |
|---|---|
| Guest VA | `0x0053D6FC` |
| RVA | `0x0013D6FC` |
| File offset | `0x0013D6FC` |
| Byte length | 59 (`0x3B`) |
| Function-byte SHA-256 | `f5ce307e45aaa4e28db03c73dbbf41e5e2de904788cdea7a2f833149062abd1c` |

The function:
1. Reads its cdecl argument from `[ESP+4]`.
2. Searches 45 eight-byte entries at guest VA `0x0063EB50`.
3. Returns the paired value from `[table + index*8 + 4]` on a match.
4. Otherwise applies the original unsigned branch/fallback mapping.
5. Pops the return address only; the caller remains responsible for argument cleanup.

The C translation uses only integer operations and bounded guest-memory reads. The host regression test binds the function at its original guest VA and checks a table hit, unsigned boundary/fallback cases, EIP/ESP behavior, dispatch-depth cleanup, final EFLAGS for the table-hit and fallback paths, table-read fault handling, and the faulting guest-stack PUSH path. The translation now models the original XOR/CMP/INC/ADD/SBB/AND flag effects and retains the PUSH/POP constant materialization as bounded guest-stack accesses.

**Important limitation:** the table at `0x0063EB50` lies in the executable's large zero-filled `.data` tail and is initialized by other game code. The regression test supplies synthetic table entries. That initialization path is not yet lifted, so this function is not yet proven useful in a complete game boot.

## Status

- The manual translation and host test are in `tools/experimental/stronghold_hd_lifted/`.
- Native asset/TGX CI run `47524304372` passed the `stronghold_hd_sub_53D6FC` host regression test, including the flag and fault-ordering checks. The same run passed all six byte-verified leaf tests and the Kernel32/WinMM HLE registry regression.
- The pcrecomp lifter is patched for the bounded integer ABI, but the Capstone function-catalog run has not yet been executed in this analysis environment.
- x87 and SSE/MMX instructions remain fail-closed.
- The function is not linked into the production XEX.
- This is the first source-specific game-code vertical slice, not a complete native port or bootable game.
