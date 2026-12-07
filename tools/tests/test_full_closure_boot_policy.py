#!/usr/bin/env python3
"""The experimental full-closure build must never fall back to the asset demo."""
from pathlib import Path

source = Path("xbox360/main.c").read_text(encoding="utf-8")
start = source.index("int main(void)")
end = source.index("\n}", start)
main = source[start:end]

marker = "#if defined(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)"
assert marker in main
# main() contains an earlier generated-closure guard for input bookkeeping.
# Anchor the policy slice to the actual boot call, then find its nearest guard;
# selecting the first macro occurrence only inspected the unrelated bool.
boot_call = "if (!run_experimental_full_closure_pe_boot())"
boot_index = main.index(boot_call)
branch_start = main.rfind(marker, 0, boot_index)
assert branch_start >= 0
branch_end = main.index("#endif", boot_index)
branch = main[branch_start:branch_end]

# The full closure is executed synchronously on the existing logic thread.
# The old worker-thread implementation is forbidden by the Xenon thread budget.
assert "if (!run_experimental_full_closure_pe_boot())" in branch
assert "!start_experimental_full_closure_guest_thread()" not in branch
assert "FULL_CLOSURE_GUEST=MAIN_THREAD_STARTED" in source
assert "FULL_CLOSURE_GUEST=THREAD_STARTED" not in source
assert "xsdk_thread_create_on(" not in source
assert "__atomic_load_n(&runtime_full_closure_process_exited, __ATOMIC_ACQUIRE) == 0u" in source
assert "__atomic_load_n(&runtime_full_closure_faulted, __ATOMIC_ACQUIRE) == 0u" in source
assert "runtime_full_closure_thread_running" not in source
assert "stronghold_win32_hle_request_user32_quit(" in source
assert "if (run_experimental_full_closure_pe_boot())" not in branch

# A physical pad disappearing or XAM system UI taking focus must synthesize
# releases for the host-injected Win32 keys and mouse buttons.
assert "const bool controller_sample_available" in main
assert "else if (guest_host_input_active" in main
assert "stronghold_gamepad_win32_release(" in main
adapter = Path("xbox360/gamepad_win32_adapter.c").read_text(encoding="utf-8")
assert "stronghold_user32_hle_release_host_input(" in adapter
assert "XAM_INPUT_NEUTRALIZED" in main

# A failed PE bootstrap must stop immediately before the host frame loop. must stop immediately before the host frame loop.
assert "runtime_fault = true" in branch
assert "running = false" in branch
assert "FULL_CLOSURE_PE_BOOT=FAIL" in source
assert "while (running)" in main

# Exactly one translated guest dispatch quantum is pumped by the host logic loop.
loop = main[main.index("while (running)"):]
assert "pump_experimental_full_closure_pe_boot()" in loop
assert "if (!pump_experimental_full_closure_pe_boot())" in loop
assert "running = false;" in loop


# The MSVC CRT's lazy critical-section API resolver recurses through its own
# lock table before the 36-slot table is initialized. Seed only the confirmed
# InitializeCriticalSectionAndSpinCount cache slot from the mapped synthetic
# Kernel32 export image before exposing the original PE entrypoint.
assert "stronghold_pe32_bootstrap_seed_kernel32_export(" in source
seed_pos = source.index("stronghold_pe32_bootstrap_seed_kernel32_export(")
ready_pos = source.index("FULL_CLOSURE_PE_BOOT=READY")
assert seed_pos < ready_pos
assert '"InitializeCriticalSectionAndSpinCount"' in source
assert "UINT32_C(0x01641EF4)" in source
assert "source=synthetic_kernel32_export" in source

print("FULL_CLOSURE_BOOT_POLICY_PASS: failed original-PE bootstrap stops before frame/input/render loop")
