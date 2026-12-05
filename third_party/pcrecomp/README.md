# Pinned pcrecomp tools

This directory contains unmodified source files from:

- Upstream: https://github.com/sp00nznet/pcrecomp
- Pinned revision: 904ac3129d0c9d05efbeec19a1dce6abbe7f5d26
- License: MIT, preserved in LICENSE.

Vendored files:
- tools/disasm/disasm32.py — recursive-descent x86-32 function recovery.
- tools/pe/pe_analyze.py — PE32 analysis and IAT map used by the disassembler.
- tools/lift/lift32_cpu.py — explicit CPU-state C lifter.

The vendored CPU lifter is not yet linked to the Xenon runtime. Its stock CPU header assumes direct guest-VA-to-host-pointer casts and a double-based x87 stack. The Stronghold port must use the project-specific bounded guest-memory ABI and retain its documented x87 representation. Do not compile generated output against the upstream runtime unchanged.

Install dependencies with:

    python3 -m pip install -r tools/requirements-pcrecomp.txt

The original Stronghold HD executable is a user-owned private input and is not stored here. Use tools/stronghold_hd_recomp_prepare.py with the exact hash-pinned executable to produce a local function catalog.
