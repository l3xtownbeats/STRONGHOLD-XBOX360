#!/usr/bin/env python3
"""The experimental full-closure build must never fall back to the asset demo."""
from pathlib import Path

source = Path("xbox360/main.c").read_text(encoding="utf-8")
start = source.index("int main(void)")
end = source.index("\n}", start)
main = source[start:end]

marker = "#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)"
assert marker in main
branch_start = main.index(marker)
branch = main[branch_start:main.index("#endif", branch_start)]

assert "if (!run_experimental_full_closure_pe_boot())" in branch
assert "diagnostic fallback disabled" in branch
assert "return 1;" in branch
assert "return 0;" in branch
assert "if (run_experimental_full_closure_pe_boot())" not in branch

# A failure branch must precede all renderer initialization in main().
failure = branch.index("diagnostic fallback disabled")
gpu_open = main.index("xsdk_gpu_open()")
assert branch_start + failure < gpu_open

print("FULL_CLOSURE_BOOT_POLICY_PASS: original-PE failure cannot fall through to diagnostic renderer")
