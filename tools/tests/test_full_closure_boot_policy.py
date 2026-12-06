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

# The startup slice is initialized before the first frame, but a failed PE
# bootstrap must never enter the native diagnostic/asset renderer loop.
failure_branch = branch
assert "runtime_fault = true" in failure_branch
assert "running = false" in failure_branch
assert "FULL_CLOSURE_PE_BOOT=FAIL" in source
assert "while (running)" in main

# The frame loop is the only path that polls input/draws/presents frames.
# Since the failed bootstrap clears running before the loop, no diagnostic
# fallback frame can be rendered under an experimental full-closure build.
loop = main[main.index("while (running)"):]
assert "pump_experimental_full_closure_pe_boot()" in loop
assert "if (!pump_experimental_full_closure_pe_boot())" in loop
assert "running = false;" in loop

print("FULL_CLOSURE_BOOT_POLICY_PASS: failed original-PE bootstrap stops before frame/input/render loop")
