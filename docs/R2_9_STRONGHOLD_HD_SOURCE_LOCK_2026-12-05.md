# R2.9 — Stronghold HD executable source lock (2026-12-05)

## Verified input

The original user-library archive `/Stronghold HD/Stronghold HD.rar` was materialized read-only for inspection and extracted with the system libarchive RAR5 reader. The executable was not uploaded to GitHub.

| Item | Size | SHA-256 |
|---|---:|---|
| `Stronghold HD.rar` | 132,672,590 bytes | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` |
| `Stronghold HD/Stronghold.exe` | 2,787,616 bytes | `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` |

The executable hash and size match the pinned values in `tools/stronghold_hd_pe32_inventory.py` and `tools/stronghold_hd_recomp_prepare.py`. This is now the authoritative input for this project.

The archive contains 924 RAR entries (918 files and 6 directory entries), with 247,952,164 bytes of uncompressed file data. The extracted file manifest is retained in the working environment; the copyrighted game binary itself is not committed to this repository.

## PE32 inventory

| Property | Verified value |
|---|---|
| Format / machine | PE32, i386 (`0x014C`) |
| Link timestamp | 2013-10-31 10:19:01 UTC |
| Image base | `0x00400000` |
| Entry point RVA / VA | `0x001394D4` / `0x005394D4` |
| SizeOfImage | `0x012AB000` (19,574,784 bytes) |
| SizeOfHeaders | `0x1000` |
| Section / file alignment | `0x1000` / `0x1000` |
| Sections | `.text`, `.rdata`, `.data`, `.rsrc` (4 total) |
| Import descriptors | 14 DLLs |
| Imported symbols | 185 |
| Base relocations | stripped; relocation directory is empty |
| TLS directory | empty |
| Security directory | file offset `0x002A7000`, size `0x1920` |

The PE has a fixed preferred image base and no relocation table. The guest loader must therefore map it at exactly `0x00400000`; the current PE32 mapper's preferred-base requirement is correct. The guest memory arena must be at least `0x012AB000` bytes before any extra heap/stack reservation.

The import surface includes Kernel32, User32, GDI32, WinMM, DirectDraw, DirectPlay, Winsock, SHFolder, COMDLG32, ADVAPI32, SHELL32, OLE32, Bink (`binkw32.dll`) and Miles Sound System (`mss32.dll`). This confirms that the original executable is a Win32/DirectDraw game and that the native port still needs explicit graphics, input, audio, video, networking and OS-API replacements/HLE.

The security directory contains an Authenticode certificate. Any modified/rebuilt executable will no longer retain the original signature.

## Important upstream mismatch

The upstream `phys-winner/pc_decomp_strhld` project pins a different Stronghold HD executable (4,755,456 bytes, SHA-256 `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede`). It is **not** this 2,787,616-byte executable. Do not reuse its recovered function addresses, generated C, or binary-specific metadata. Only the pinned pcrecomp lifter/runtime source may be reused after the project-specific ABI adaptation.

## First control-flow probe and function slice

A GNU objdump 2.44 probe against this exact executable produced a linear-sweep inventory of 399,995 instruction records, 2,576 direct-call targets and 17,557 direct-call edges. An entry-rooted probe from `0x005394D4` reached 16,324 instruction records, 316 unique direct-call targets, 1,034 direct-call edges and 28 indirect-jump terminators. These are candidate/control-flow counts, not verified function boundaries; data-as-code and tail-call ambiguity remain.

The first manually translated integer-only function slice is `sub_53D6FC` at `0x0053D6FC` (59 bytes; function-byte SHA-256 `f5ce307e45aaa4e28db03c73dbbf41e5e2de904788cdea7a2f833149062abd1c`). It is compiled and host-tested under `tools/experimental/stronghold_hd_lifted/`. It performs a 45-entry lookup at guest VA `0x0063EB50` and unsigned fallback mapping. The regression test uses synthetic table contents; it does not claim that the game's runtime initialization of that table has been lifted.

## Next technical gate

1. Run the pinned Capstone recursive-descent pcrecomp function catalog against this exact SHA-locked executable; Capstone is not installed in the current analysis container.
2. Review candidate boundaries and call graph, including the 28 indirect-jump terminators, before lifting additional functions.
3. Compare pcrecomp-generated output for `sub_53D6FC` with the manual reference translation, then differential-test against an x86 reference emulator.
4. Keep x87 and SSE/MMX instructions fail-closed until their Xenon-safe implementations are validated.
5. Keep all experimental recompiler/HLE modules out of the production XEX target until these gates pass.

This source lock is evidence of input identity and PE structure only. It does not claim that the executable has been fully lifted, that a complete native engine exists, or that the game boots on Xenia/Xbox 360.
