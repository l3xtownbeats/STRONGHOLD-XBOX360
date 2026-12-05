# Stronghold HD stream reader audit — 0x00535945

## Pinned input

- Executable: `Stronghold.exe`
- SHA-256: `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`
- PE image base: `0x00400000`
- Function VA: `0x00535945`
- Function size: 1,473 bytes
- Recovered CFG: 136 basic blocks, 515 instructions
- CALL instructions: 30 (22 direct internal calls, 8 indirect calls)

These counts are from the pinned PE and the full pcrecomp CFG. They do not imply that the function has been lifted or executed.

## Indirect call resolution

The exact PE import inventory resolves two of the three indirect-call pointer slots:

| Pointer slot | Resolved target | Call sites | Count |
|---|---|---|---:|
| `0x0055216C` | `KERNEL32.dll!ReadFile` | `0x00535B40`, `0x00535BF8`, `0x00535E24` | 3 |
| `0x00552080` | `KERNEL32.dll!GetLastError` | `0x00535C02`, `0x00535D49`, `0x00535E2E`, `0x00535ECA` | 4 |
| `0x0063FE08` | Not a PE IAT slot; target not yet proven | `0x00535D3C` | 1 |

### Evidence for the non-IAT pointer at 0x0063FE08

At call site `0x00535D3C`, the caller pushes six arguments in reverse order:

1. output character capacity from `EAX`
2. output wide-character buffer from `[EBP+0x0C]`
3. input byte count from `EBX`
4. input byte buffer from `[EBP-0x0C]`
5. flags `0`
6. code page `0xFDE9` (decimal 65001, UTF-8)

That argument layout matches the Win32 `MultiByteToWideChar(CP_UTF8, 0, input, input_bytes, output, output_chars)` signature. This is a strong signature match, **not yet proof of the function-pointer target**: `0x0063FE08` is outside the PE import table. Its initialization and all cross-references must be recovered before binding it to an HLE export.

## Direct internal call targets

The remaining 22 CALLs are internal calls, not Win32 imports:

| Target | Call count | Call sites |
|---|---:|---|
| `0x0053D737` | 7 | `0x00535967`, `0x00535990`, `0x005359D6`, `0x00535A42`, `0x00535A7A`, `0x00535CCF`, `0x00535ED7` |
| `0x0053D74A` | 6 | `0x0053595F`, `0x00535989`, `0x005359CF`, `0x00535A3B`, `0x00535A85`, `0x00535EE2` |
| `0x005428A0` | 4 | `0x00535A9F`, `0x00535C43`, `0x00535D1D`, `0x00535E83` |
| `0x00536F3A` | 2 | `0x005359A0`, `0x00535A52` |
| `0x00539E35` | 1 | `0x00535A6D` |
| `0x0053D75D` | 1 | `0x00535D50` |
| `0x005343B4` | 1 | `0x00535D63` |

Their exact bodies must be inspected before assigning semantics or implementing the lift. No guessed helper names or fake returns are introduced here.

## Confirmed behavior visible at the call sites

- The function reads from a guest file handle using `ReadFile`.
- On failed reads it queries `GetLastError` and branches on the returned Win32 error value.
- It contains a conversion path that passes UTF-8 code page 65001 and a six-argument layout matching `MultiByteToWideChar`.
- At least one read path uses an `OVERLAPPED` argument; other paths pass a null `OVERLAPPED` pointer. The lift must preserve both call forms, buffer/count pointers, partial-read handling, and error propagation.

## Lift gate

**Status: analysis only — no function lift committed.**

Before translating this 1,473-byte function:

1. Recover the initialization and all xrefs for `0x0063FE08` and prove its actual target.
2. Dump and inspect all seven direct helper bodies listed above.
3. Preserve the exact `ReadFile` and `GetLastError` argument/stack behavior, including partial reads and error branches.
4. Add differential tests for successful full reads, partial reads, EOF, invalid handles, access errors, and UTF-8 conversion failure.
5. Compile and execute the generated/lifted function against the host guest-memory ABI before considering production integration.

The production XEX still does not execute this original PC function. This audit is not a game-boot or release claim.
