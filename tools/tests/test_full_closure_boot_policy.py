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

assert "if (!run_experimental_full_closure_pe_boot() ||" in branch
assert "!start_experimental_full_closure_guest_thread()" in branch
assert "FULL_CLOSURE_GUEST=THREAD_STARTED" in source
assert "xsdk_thread_create_on(" in source
assert "stronghold_win32_hle_request_user32_quit(" in source
assert "if (run_experimental_full_closure_pe_boot())" not in branch

# The PE bootstrap and dedicated guest worker must initialise before the host
# frame/input loop. A failed bootstrap or thread creation must stop immediately.
failure_branch = branch
assert "runtime_fault = true" in failure_branch
assert "running = false" in failure_branch
assert "FULL_CLOSURE_PE_BOOT=FAIL" in source
assert "while (running)" in main

# The host frame loop remains responsible for input/presentation while the
# translated PE guest runs on a separate Xenon thread.
loop = main[main.index("while (running)"):]
assert "pump_experimental_full_closure_pe_boot()" in loop
assert "if (!pump_experimental_full_closure_pe_boot())" in loop
assert "running = false;" in loop

print("FULL_CLOSURE_BOOT_POLICY_PASS: failed original-PE bootstrap stops before frame/input/render loop")
