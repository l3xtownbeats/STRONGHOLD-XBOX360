#!/usr/bin/env python3
"""The experimental full-closure build must never fall back to the asset demo."""
import json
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

# Guest execution must run independently of the Xenos render/present thread.
assert "if (!run_experimental_full_closure_pe_boot())" in branch
assert "FULL_CLOSURE_GUEST=WORKER_STARTED" in source
assert "xsdk_thread_create_on(" in source
assert "runtime_full_closure_guest_worker" in source
assert "stronghold_pe32_bootstrap_step(bootstrap)" in source
assert "NtCreateEvent(" in source
assert "frame_ready_event" in source and "frame_consumed_event" in source
assert "stronghold_ddraw_hle_set_present(" in source
assert "runtime_full_closure_poll_guest_frame(" in source
assert "FULL_CLOSURE_SEH_TIB" in source
assert "FULL_CLOSURE_SEH_HANDLER" in source
assert "FULL_CLOSURE_SEH_FRAME" in source
assert "FULL_CLOSURE_SEH_RESULT" in source
assert "FULL_CLOSURE_DISPATCH_STEP" in source
assert "FULL_CLOSURE_NULL_GUARD_CALL ordinal=%u" in source
assert "dispatch_trace_stack_words_before" in Path("xbox360/recomp_cpu.h").read_text(encoding="utf-8")
assert "stronghold_guest_read32(" in Path("xbox360/recomp_dispatch.c").read_text(encoding="utf-8")
assert "FULL_CLOSURE_GUEST_CONTEXT reason=%s" in source
worker_start = source.index("static uint32_t runtime_full_closure_guest_worker(void *user)\n{")
worker_end = source.index("\nstatic bool pump_experimental_full_closure_pe_boot", worker_start)
worker = source[worker_start:worker_end]
exit_branch = worker.index("if (status == STRONGHOLD_PE32_BOOTSTRAP_PROCESS_EXITED)")
exit_log = worker.index('log_full_closure_guest_context(bootstrap, "PROCESS_EXIT");', exit_branch)
exit_return = worker.index("return bootstrap->runtime.context.process_exit_code;", exit_branch)
assert exit_log < exit_return, "process-exit diagnostics must be captured before the guest worker returns"
assert 'log_full_closure_guest_context(bootstrap, "FAULT");' in worker
assert "stack[6]" in source
assert "FULL_CLOSURE_DISPATCH_HISTORY" in source
assert "runtime_full_closure_guest_frame_rgb565" not in source
# The main/render pump is monitor-only and must never dispatch guest code itself.
pump_start = source.index("static bool pump_experimental_full_closure_pe_boot(void)")
pump_end = source.index("static void close_experimental_full_closure_pe_boot", pump_start)
pump = source[pump_start:pump_end]
assert "stronghold_pe32_bootstrap_step(" not in pump
assert "__atomic_load_n(" in pump and "runtime_full_closure_faulted" in pump
assert "stronghold_win32_hle_request_user32_quit(" in source
# Bootstrap memory and kernel event objects may be destroyed only after worker join.
close_start = source.index("static void close_experimental_full_closure_pe_boot(void)")
close_end = source.index("\n}\n#endif", close_start)
close = source[close_start:close_end]
assert "NtWaitForSingleObjectEx(" in close
assert close.index("NtWaitForSingleObjectEx(") < close.index("stronghold_pe32_bootstrap_destroy(")
assert "STOP_TIMEOUT" in close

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

# The exact Win32 HLE context used by the original guest must have its FATX
# backend bound before image loading/guest dispatch, not just host-side assets.
bootstrap_init = source.index(
    "if (!stronghold_pe32_bootstrap_init(&runtime_full_closure_bootstrap))")
file_backend_bind = source.index(
    "stronghold_platform_bind_win32_hle_file_ops(", bootstrap_init)
guest_image_load = source.index(
    "stronghold_pe32_bootstrap_load(", bootstrap_init)
assert bootstrap_init < file_backend_bind < guest_image_load
assert "FULL_CLOSURE_WIN32_FILE_BACKEND=READY" in source
assert "reason=win32_file_backend_bind" in source
assert "UINT32_C(0x01641EF4)" in source
assert "source=synthetic_kernel32_export" in source

# The startup PE has a local CRT SEH handler installed by an immediate PUSH,
# not a CALL. Keep its explicit closure seed and verified frame window in sync.
closure_workflow = Path(".github/workflows/pcrecomp-startup-closure-lift.yml").read_text(encoding="utf-8")
seh_dispatch = Path("xbox360/win32_seh_dispatch.c").read_text(encoding="utf-8")
seh_test = Path("xbox360/tests/test_win32_seh.c").read_text(encoding="utf-8")
assert "tools/recon/stronghold_hd_eh3_seed_functions.json" in closure_workflow
assert "tools/recon/stronghold_hd_shared_block_aliases.json" in closure_workflow
assert "test_stronghold_hd_shared_block_aliases.py" in closure_workflow
shared_alias_test = Path("tools/tests/test_stronghold_hd_shared_block_aliases.py").read_text(encoding="utf-8")
assert 'expected_hex = expected.get("bytes")' in shared_alias_test
assert 'expected_hex is None or' in shared_alias_test
assert "alias_seeds = aliases + shared_aliases + shared_block_aliases" in closure_workflow
assert "SHARED_BLOCK_CLOSURE_GATE_PASS aliases=22 zero_todo=22" in closure_workflow
assert closure_workflow.count('"0x00548EA2", "0x005485F8", "0x005485CA", "0x005427E2", "0x00542CF6",') == 2
assert "expected exact twenty-two block aliases" in closure_workflow
assert "all twenty-two verified shared-block entries must be zero-TODO lifted" in closure_workflow
assert 'not set(expected_shared_block_vas).issubset(safe_vas)' in closure_workflow
assert "RUNTIME_DISPATCH_CLOSURE_GATE_PASS observed_targets=45 zero_todo=45" in closure_workflow
assert 'not set(expected_runtime_dispatch_vas).issubset(safe_vas)' in closure_workflow
assert "CRT_CPP_INIT_TABLE_CLOSURE_GATE_PASS slots=259 roots=258 zero_todo=258" in closure_workflow
closure_lift = Path("tools/recon/lift_direct_call_closure.sh").read_text(encoding="utf-8")
assert "shared_epilog_vas +" in closure_lift
assert "shared_block_vas +" in closure_lift
assert "0x00534413, 0x00548EA2, 0x005485F8, 0x005485CA, 0x005427E2, 0x00542CF6," in closure_lift
assert "crt_cpp_init_vas +" in closure_lift
assert "runtime_dispatch_seeds +" in closure_lift
assert "runtime_dispatch_seeds = (" in closure_lift
assert "0x0054E201, 0x0054E226, 0x00550E66, 0x004D3FA0," in closure_lift
assert "0x00551784, 0x00458150, 0x00551770, 0x00551760, 0x004548A0, 0x00551750," in closure_lift
assert "0x00551740, 0x00408750, 0x004083A0," in closure_lift
assert "0x00551730," in closure_lift
assert "0x00551720," in closure_lift
assert "0x00551710," in closure_lift
assert "0x00551700," in closure_lift
assert "0x005516F0," in closure_lift
assert "0x005516E0, 0x005516D0, 0x005516C0, 0x005516B0, 0x005516A0, 0x00551690, 0x00551680, 0x00551670, 0x00551660," in closure_lift
assert "0x00551610," in closure_lift
assert "0x00551600, 0x0043FBC0, 0x005515F0, 0x005515E0, 0x005515D0, 0x005515C0, 0x005515B0, 0x00551590, 0x005515A0, 0x00551580, 0x00551570, 0x0045B560," in closure_lift
root_spec_start = closure_lift.index("runtime_dispatch_root_specs = {")
root_spec_end = closure_lift.index(chr(10) + "if tuple(runtime_dispatch_root_specs)", root_spec_start)
runtime_root_specs = closure_lift[root_spec_start:root_spec_end]
# Parse the complete dict assignment so a misplaced root after its closing brace fails CI.
compile(runtime_root_specs, "<runtime_dispatch_root_specs>", "exec")
assert "0x0054E201:" in runtime_root_specs
assert "0x0054E226:" in runtime_root_specs
assert "0x00550E66:" in runtime_root_specs
assert "0x004D3FA0:" in runtime_root_specs
assert "0x00551784:" in runtime_root_specs
assert "0x00458150:" in runtime_root_specs
assert "0x00551770:" in runtime_root_specs
assert "0x00551760:" in runtime_root_specs
assert "0x004548A0:" in runtime_root_specs
assert "0x00551750:" in runtime_root_specs
assert "0x00551740:" in runtime_root_specs
assert "0x00408750:" in runtime_root_specs
assert "0x004083A0:" in runtime_root_specs
assert "0x00551730:" in runtime_root_specs
assert "0x00551720:" in runtime_root_specs
assert "0x00551710:" in runtime_root_specs
assert "0x00551700:" in runtime_root_specs
assert "0x005516F0:" in runtime_root_specs
assert "0x005516E0:" in runtime_root_specs
assert "0x005516D0:" in runtime_root_specs
assert "0x005516C0:" in runtime_root_specs
assert "0x005516B0:" in runtime_root_specs
assert "0x005516A0:" in runtime_root_specs
assert "0x00551690:" in runtime_root_specs
assert "0x00551680:" in runtime_root_specs
assert "0x00551670:" in runtime_root_specs
assert "0x00551660:" in runtime_root_specs
assert "0x00551650:" in runtime_root_specs
assert "0x00551640:" in runtime_root_specs
assert "0x00551630:" in runtime_root_specs
assert "0x00551620:" in runtime_root_specs
assert "0x00551610:" in runtime_root_specs
assert "0x0043DEA0:" in runtime_root_specs
assert "0x00551600:" in runtime_root_specs
assert "0x0043FBC0:" in runtime_root_specs
assert "0x005515F0:" in runtime_root_specs
assert "0x005515E0:" in runtime_root_specs
assert "0x005515D0:" in runtime_root_specs
assert "0x005515C0:" in runtime_root_specs
assert "0x005515B0:" in runtime_root_specs
assert "0x005515A0:" in runtime_root_specs
assert '"bytes": "b9f80c8d00e9b6aef0ff"' in runtime_root_specs
assert '"bytes": "b99c029e00e9c6aef0ff"' in runtime_root_specs
assert '"bytes": "b96862c600e9d6aef0ff"' in runtime_root_specs
assert '"bytes": "b9d49b8800e9e6aef0ff"' in runtime_root_specs
assert '"site_va": 0x005515B5' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"resolver_trace_ordinal": 283827' in runtime_root_specs
assert '"resolver_eax_after": 0x005515B0' in runtime_root_specs
assert '"bytes": "b900f7a000e9f6aef0ff"' in runtime_root_specs
assert '"site_va": 0x005515A5' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"resolver_trace_ordinal": 283840' in runtime_root_specs
assert '"resolver_eax_after": 0x005515A0' in runtime_root_specs
assert '"site_va": 0x005515C5' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"resolver_trace_ordinal": 283814' in runtime_root_specs
assert '"resolver_eax_after": 0x005515C0' in runtime_root_specs
assert '"dispatch_guest_va": 0x01808080' in runtime_root_specs
assert '"site_va": 0x005515D5' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"site_va": 0x005515E5' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"bytes": "b9ecd79200e9a6aef0ff"' in runtime_root_specs
assert '"site_va": 0x005515F5' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"bytes": "8b410885c0740750e807650f0059c3"' in runtime_root_specs
assert '"bytes": "b9189d8c00e986c8eeff"' in runtime_root_specs
assert '"bytes": "b9c0e12901e9b6e5eeff"' in runtime_root_specs
assert '"bytes": "568bf18b467885c0740950e8e4470f0083c4048b868000000085c0740950e8d1470f0083c4048b868800000085c0740950e8be470f0083c4048bb69000000085f6740956e8ab470f0083c4045ec3"' in runtime_root_specs
assert '"target_va": 0x0043FBC0' in runtime_root_specs
assert '"site_va": 0x00551605' in runtime_root_specs
assert '"target_va": 0x0043DEA0' in runtime_root_specs
assert '"site_va": 0x00551615' in runtime_root_specs
assert '"bytes": "b9d8b3da00e946aef0ff"' in runtime_root_specs
assert '"bytes": "b9d0f64101e956aef0ff"' in runtime_root_specs
assert '"bytes": "b9b80c8d00e966aef0ff"' in runtime_root_specs
assert '"bytes": "b90c158d00e97632f0ff"' in runtime_root_specs
assert '"bytes": "b960306201e926aef0ff"' in runtime_root_specs
assert '"bytes": "b918cf2901e936aef0ff"' in runtime_root_specs

def runtime_root_spec(address):
    marker = f"    {address}: {{"
    start = runtime_root_specs.index(marker)
    following = runtime_root_specs.find("\n    0x", start + len(marker))
    return runtime_root_specs[start:] if following < 0 else runtime_root_specs[start:following]

new_tls_callback_spec = runtime_root_spec("0x00551610")
assert '"host_va": 0x0053EE07' in new_tls_callback_spec
assert '"site_va": 0x0053EE2D' in new_tls_callback_spec
assert '"pointer_load_site_va": 0x0053EE2B' in new_tls_callback_spec
assert '"pointer_load_bytes": "ffd6"' in new_tls_callback_spec
assert '"pointer_load_operand": "esi"' in new_tls_callback_spec
tail_target_spec = runtime_root_spec("0x00551610")
cleanup_551600_spec = runtime_root_spec("0x00551600")
cleanup_43fbc0_spec = runtime_root_spec("0x0043FBC0")
callback_5515f0_spec = runtime_root_spec("0x005515F0")
callback_5515e0_spec = runtime_root_spec("0x005515E0")
callback_5515d0_spec = runtime_root_spec("0x005515D0")
callback_5515c0_spec = runtime_root_spec("0x005515C0")
callback_5515b0_spec = runtime_root_spec("0x005515B0")
callback_5515a0_spec = runtime_root_spec("0x005515A0")
callback_551580_spec = runtime_root_spec("0x00551580")
assert "0x00551580:" in runtime_root_specs
assert "0x00551570:" in runtime_root_specs
callback_551570_spec = runtime_root_spec("0x00551570")
assert '"bytes": "b97862c600e926aff0ff"' in callback_551570_spec
assert '"site_va": 0x00551575' in callback_551570_spec
assert '"target_va": 0x0045C4A0' in callback_551570_spec
assert '"resolver_trace_ordinal": 283840' in callback_551570_spec
assert '"resolver_eax_after": 0x00551570' in callback_551570_spec
assert '"dispatch_trace_ordinal": 283847' in callback_551570_spec
assert '"dispatch_eip_after": 0x00551570' in callback_551570_spec
assert '"bytes": "b990cf2901e9d69ff0ff"' in callback_551580_spec
assert '"target_va": 0x0045B560' in callback_551580_spec
assert '"mnemonic": "jmp"' in callback_551580_spec
assert '"resolver_guest_va": 0x0053EE07' in callback_551580_spec
assert '"resolver_trace_ordinal": 283840' in callback_551580_spec
assert '"resolver_eip_after": 0x00551580' in callback_551580_spec
assert '"resolver_eax_after": 0x00551580' in callback_551580_spec
assert '"dispatch_guest_va": 0x0053EDFE' in callback_551580_spec
assert '"dispatch_trace_ordinal": 283847' in callback_551580_spec
assert '"dispatch_eip_after": 0x00551580' in callback_551580_spec
assert '"dispatch_exception": 0xE0000003' in callback_551580_spec
leaf_45b560_spec = runtime_root_spec("0x0045B560")
assert "0x0045B560:" in runtime_root_specs
assert '"bytes": "c7410802000000c3"' in leaf_45b560_spec
assert '"host_va": 0x00551580' in leaf_45b560_spec
assert '"site_va": 0x00551585' in leaf_45b560_spec
assert '"bytes": "e9d69ff0ff"' in leaf_45b560_spec
assert '"mnemonic": "jmp"' in leaf_45b560_spec
assert '"target_va": 0x0045B560' in leaf_45b560_spec
assert '"source_root_va": 0x00551580' in leaf_45b560_spec
assert '"dispatch_guest_va": 0x00551580' in leaf_45b560_spec
assert '"dispatch_trace_ordinal": 283871' in leaf_45b560_spec
assert '"dispatch_eip_after": 0x0045B560' in leaf_45b560_spec
assert '"dispatch_exception": 0xE0000003' in leaf_45b560_spec
callback_551590_spec = runtime_root_spec("0x00551590")
assert '"host_va": 0x00538259' in callback_5515e0_spec
assert '"site_va": 0x005382D7' in callback_5515e0_spec
assert '"pointer_load_site_va": 0x005382D1' in callback_5515e0_spec
assert '"pointer_load_bytes": "e8316b0000"' in callback_5515e0_spec
assert '"pointer_load_operand": "0x53ee07"' in callback_5515e0_spec
assert '"host_va": 0x00538259' in callback_5515d0_spec
assert '"site_va": 0x005382D7' in callback_5515d0_spec
assert '"pointer_load_site_va": 0x005382D1' in callback_5515d0_spec
assert '"pointer_load_bytes": "e8316b0000"' in callback_5515d0_spec
assert '"pointer_load_operand": "0x53ee07"' in callback_5515d0_spec
assert '"host_va": 0x00538259' in callback_5515c0_spec
assert '"site_va": 0x005382D7' in callback_5515c0_spec
assert '"pointer_load_site_va": 0x005382D1' in callback_5515c0_spec
assert '"pointer_load_bytes": "e8316b0000"' in callback_5515c0_spec
assert '"pointer_load_operand": "0x53ee07"' in callback_5515c0_spec
assert '"host_va": 0x00538259' in callback_5515b0_spec
assert '"site_va": 0x005382D7' in callback_5515b0_spec
assert '"pointer_load_site_va": 0x005382D1' in callback_5515b0_spec
assert '"pointer_load_bytes": "e8316b0000"' in callback_5515b0_spec
assert '"pointer_load_operand": "0x53ee07"' in callback_5515b0_spec
assert '"host_va": 0x00538259' in callback_5515a0_spec
assert '"site_va": 0x005382D7' in callback_5515a0_spec
assert '"pointer_load_site_va": 0x005382D1' in callback_5515a0_spec
assert '"pointer_load_bytes": "e8316b0000"' in callback_5515a0_spec
assert '"pointer_load_operand": "0x53ee07"' in callback_5515a0_spec
assert '"host_va": 0x00538259' in callback_551590_spec
assert '"site_va": 0x005382D7' in callback_551590_spec
assert '"pointer_load_site_va": 0x005382D1' in callback_551590_spec
assert '"pointer_load_bytes": "e8316b0000"' in callback_551590_spec
assert '"bytes": "b980fba000e906aff0ff"' in callback_551590_spec
assert '"resolver_trace_ordinal": 283853' in callback_551590_spec
assert '"dispatch_trace_ordinal": 283857' in callback_551590_spec
assert '"host_va": 0x00538259' in callback_5515f0_spec
assert '"site_va": 0x005382D7' in callback_5515f0_spec
assert '"pointer_load_site_va": 0x005382D1' in callback_5515f0_spec
assert '"pointer_load_bytes": "e8316b0000"' in callback_5515f0_spec
assert '"pointer_load_operand": "0x53ee07"' in callback_5515f0_spec
assert '"host_va": 0x00538259' in cleanup_551600_spec
assert '"site_va": 0x005382D7' in cleanup_551600_spec
assert '"pointer_load_site_va": 0x005382D1' in cleanup_551600_spec
assert '"target_va": 0x0043FBC0' in cleanup_551600_spec
assert "0x0043FC0D" in cleanup_43fbc0_spec
assert '"site_va": 0x00551615' in tail_target_spec
assert '"target_va": 0x0043DEA0' in tail_target_spec

startup_dispatch_spec = runtime_root_spec("0x00551640")
assert '"host_va": 0x005394D4' in startup_dispatch_spec
assert '"pre_dispatch_eip": 0x005394D4' in startup_dispatch_spec
assert '"post_dispatch_eip": 0x00551640' in startup_dispatch_spec
assert '"observed_target": 0x00551640' in startup_dispatch_spec
assert '"dispatch_step": 1' in startup_dispatch_spec
assert '"site_va": 0x00551645' in startup_dispatch_spec
assert '"bytes": "e956aef0ff"' in startup_dispatch_spec

for address in ("0x005516A0", "0x00551690", "0x00551680", "0x00551670", "0x00551660", "0x00551650", "0x00551630", "0x00551620"):
    callback_spec = runtime_root_spec(address)
    assert '"host_va": 0x00538259' in callback_spec
    assert '"site_va": 0x005382D7' in callback_spec
    assert '"pointer_load_site_va": 0x005382D1' in callback_spec
    assert '"pointer_load_bytes": "e8316b0000"' in callback_spec
    assert '"pointer_load_operand": "0x53ee07"' in callback_spec
assert '"site_va": 0x00551655' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"site_va": 0x00551665' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"site_va": 0x00551675' in runtime_root_specs
assert '"pointer_load_site_va": 0x0053EDB4' in runtime_root_specs
assert '"site_va": 0x0053EDB6' in runtime_root_specs
assert '"bytes": "b990cfe000e916aef0ff"' in runtime_root_specs
assert '"site_va": 0x00551685' in runtime_root_specs
assert '"bytes": "b9f09b8800e906aef0ff"' in runtime_root_specs
assert '"site_va": 0x00551695' in runtime_root_specs
assert '"bytes": "b938a9a100e9f6adf0ff"' in runtime_root_specs
assert '"site_va": 0x005516A5' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"pointer_load_site_va": 0x0053EDB4' in runtime_root_specs
assert '"site_va": 0x0053EDB6' in runtime_root_specs
assert '"bytes": "b9e06eae00e9e6adf0ff"' in runtime_root_specs
assert '"site_va": 0x005516B5' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"pointer_load_site_va": 0x0053EDB4' in runtime_root_specs
assert '"site_va": 0x0053EDB6' in runtime_root_specs
assert '"bytes": "b9f80d5c01e9d6adf0ff"' in runtime_root_specs
assert '"site_va": 0x005516C5' in runtime_root_specs
assert '"pointer_load_site_va": 0x0053EDB4' in runtime_root_specs
assert '"site_va": 0x0053EDB6' in runtime_root_specs
assert '"bytes": "b9c0d8c700e9c6adf0ff"' in runtime_root_specs
assert '"site_va": 0x005516D5' in runtime_root_specs
assert '"pointer_load_site_va": 0x0053EDB4' in runtime_root_specs
assert '"site_va": 0x0053EDB6' in runtime_root_specs
assert '"bytes": "b948e0cb00e9b6adf0ff"' in runtime_root_specs
assert '"site_va": 0x005516E5' in runtime_root_specs
assert '"pointer_load_site_va": 0x0053EDE4' in runtime_root_specs
assert '"site_va": 0x0053EDF2' in runtime_root_specs
assert '"bytes": "b900d89200e9a6adf0ff"' in runtime_root_specs
assert '"site_va": 0x005516F5' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"pointer_load_site_va": 0x005382D1' in runtime_root_specs
assert '"site_va": 0x005382D7' in runtime_root_specs
assert '"bytes": "b918198d00e996adf0ff"' in runtime_root_specs
assert '"site_va": 0x00551705' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"pointer_load_site_va": 0x005382D1' in runtime_root_specs
assert '"site_va": 0x005382D7' in runtime_root_specs
assert '"bytes": "b9f8029e00e986adf0ff"' in runtime_root_specs
assert '"site_va": 0x00551715' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"pointer_load_site_va": 0x005382D1' in runtime_root_specs
assert '"site_va": 0x005382D7' in runtime_root_specs
assert '"bytes": "b928c69d00e976adf0ff"' in runtime_root_specs
assert '"site_va": 0x00551725' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"pointer_load_site_va": 0x005382D1' in runtime_root_specs
assert '"bytes": "b9d8346201e96631f0ff"' in runtime_root_specs
assert '"site_va": 0x00551735' in runtime_root_specs
assert '"target_va": 0x004548A0' in runtime_root_specs
assert '"pointer_load_site_va": 0x005382D1' in runtime_root_specs
assert '"site_va": 0x005382D7' in runtime_root_specs
assert '"bytes": "b998533d01e90670ebff"' in runtime_root_specs
assert '"bytes": "e94bfcffff"' in runtime_root_specs
assert '"target_va": 0x004083A0' in runtime_root_specs
assert '"bytes": "56578bf933f6568bcfe872ffffff83c60183fe027cf05f5ec3"' in runtime_root_specs
assert '"bytes": "b920de9d00e946adf0ff"' in runtime_root_specs
assert '"site_va": 0x00551755' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"bytes": "ffd0"' in runtime_root_specs
assert "RUNTIME_DISPATCH_TAILCALL_PE_AUDIT_PASS" in closure_lift
assert '"bytes": "b9a073c600e93631f0ff"' in runtime_root_specs
assert '"site_va": 0x00551765' in runtime_root_specs
assert '"target_va": 0x004548A0' in runtime_root_specs
assert '"bytes": "8b0185c0740750e808fb0d0059c3"' in runtime_root_specs
assert '"bytes": "b9b059d000e926adf0ff"' in runtime_root_specs
assert '"site_va": 0x00551775' in runtime_root_specs
assert '"target_va": 0x0045C4A0' in runtime_root_specs
assert '"host_va": 0x00538259' in runtime_root_specs
assert '"site_va": 0x005382D7' in runtime_root_specs
assert '"pointer_load_site_va": 0x005382D1' in runtime_root_specs
assert '"pointer_load_bytes": "e8316b0000"' in runtime_root_specs
assert '"pointer_load_operand": "0x53ee07"' in runtime_root_specs
assert "RUNTIME_DISPATCH_INDIRECT_CALLBACK_PE_AUDIT_PASS" in closure_lift
assert '"tailcall_evidence": {' in runtime_root_specs
assert '"site_va": 0x00550E25' in runtime_root_specs
assert '"site_va": 0x00551789' in runtime_root_specs
assert "RUNTIME_DISPATCH_TAILCALL_PE_AUDIT_PASS" in closure_lift
assert "tail-call provenance mismatch" in closure_lift
assert '"bytes": "b9e0146401e8ea1dfeff687a175500e82835feff59c3"' in runtime_root_specs
assert "PE32 TLS resolver at 0x0053ED90" in closure_lift
assert '"bytes": "b904156401e9c269f0ff"' in runtime_root_specs
assert '"bytes": "51578b3985ff74416a008d4c2408e84fab0d008b470485c0760b83f8ff730683c0ff894704568b7704f7de1bf6f7d68d4c240823f7e849ab0d0085f6740a8b068b106a018bceffd25e5f59c3"' in runtime_root_specs
assert '"indirect_call_evidence": {' in runtime_root_specs
assert '"pointer_load_site_va": 0x0053EE33' in runtime_root_specs
assert "RUNTIME_DISPATCH_INDIRECT_CALLBACK_PE_AUDIT_PASS" in closure_lift
assert "runtime_dispatch_entry_end = runtime_dispatch_root_va + expected_runtime_dispatch_size" in closure_lift
assert "RUNTIME_DISPATCH_CLOSURE_GATE_PASS observed_targets=45 zero_todo=45" in closure_workflow

assert '"crt_cpp_init_table_manifest"' in closure_lift
assert 'bytes(section.Name).split(bytes([0]), 1)[0] == b".text"' in closure_lift
assert "SHARED_BLOCK_ALIAS_FAIL" in closure_lift
assert "shared_block_seed_rows_by_va" in closure_lift
assert 'if seed_row.get("call_return_evidence"):' in closure_lift
assert 'allowed_kinds.add("start")' in closure_lift
assert 'expected_shared_block_kinds["0x0053E9C3"] = {"alias", "start"}' in closure_workflow
assert 'expected_shared_block_kinds["0x00542CF6"] = {"alias", "start"}' in closure_workflow
assert "call_return_entry=2" in closure_workflow
assert "RUNTIME_DISPATCH_SEED_FAIL: PE bytes/instructions mismatch" in closure_lift
assert '"runtime_dispatch_seed_manifest"' in closure_lift

# Regression: the last Xenia dispatch stop was a CALL-return continuation,
# not a PE function start. Keep its exact runtime evidence in the closure roots.
shared_block_manifest = json.loads(Path(
    "tools/recon/stronghold_hd_shared_block_aliases.json"
).read_text(encoding="utf-8"))
e9c3_alias = next(
    row for row in shared_block_manifest.get("seeds", [])
    if row.get("va") == "0x0053E9C3"
)
assert e9c3_alias.get("kind") == "PE32_CRT_CALLBACK_RETURN_CONTINUATION_ALIAS"
assert e9c3_alias.get("entry_kind") == "alias"
assert e9c3_alias.get("size_bytes") == 7
assert e9c3_alias.get("instruction_count") == 2
assert e9c3_alias.get("bytes") == "33c0e993010000"
assert e9c3_alias.get("call_return_evidence") == [{
    "host_va": "0x0053E993",
    "site_va": "0x0053E9BE",
    "bytes": "e8d3fcffff",
    "call_target_va": "0x0053E696",
    "return_va": "0x0053E9C3",
}]
assert e9c3_alias.get("runtime_evidence", {}).get("dispatch_fault_target") == "0x0053E9C3"

allocator_alias = next(
    row for row in shared_block_manifest.get("seeds", [])
    if row.get("va") == "0x005485F8"
)
assert allocator_alias.get("kind") == "PE32_RUNTIME_SHARED_BLOCK_ALIAS"
assert allocator_alias.get("entry_kind") == "alias"
assert allocator_alias.get("size_bytes") == 23
assert allocator_alias.get("instruction_count") == 48
assert allocator_alias.get("catalog_span_verified") is True
assert allocator_alias.get("bytes") == "83fee076cd56e8c582ffff59e82e51ffffc7000c000000"
assert allocator_alias.get("branch_evidence") == [{
    "host_va": "0x00548424",
    "site_va": "0x0054845F",
    "bytes": "0f8593010000",
    "mnemonic": "jne",
    "op_str": "0x5485f8",
    "target_va": "0x005485F8",
}]
assert allocator_alias.get("runtime_evidence", {}).get("dispatch_fault_target") == "0x005485F8"

allocator_retry_alias = next(
    row for row in shared_block_manifest.get("seeds", [])
    if row.get("va") == "0x005485CA"
)
assert allocator_retry_alias.get("kind") == "PE32_RUNTIME_SHARED_BLOCK_ALIAS"
assert allocator_retry_alias.get("entry_kind") == "alias"
assert allocator_retry_alias.get("size_bytes") == 46
assert allocator_retry_alias.get("instruction_count") == 48
assert allocator_retry_alias.get("catalog_span_verified") is True
assert allocator_retry_alias.get("bytes") == "85f675014656536a00ff35401a6401ff15cc2055008bf885ff75563905b81e6401743456e8d582ffff5985c0741f"
assert allocator_retry_alias.get("branch_evidence") == [{
    "host_va": "0x005485F8",
    "site_va": "0x005485FB",
    "bytes": "76cd",
    "mnemonic": "jbe",
    "op_str": "0x5485ca",
    "target_va": "0x005485CA",
}]
assert allocator_retry_alias.get("runtime_evidence", {}).get("dispatch_fault_target") == "0x005485CA"

crt_tls_retry_alias = next(
    row for row in shared_block_manifest.get("seeds", [])
    if row.get("va") == "0x005427E2"
)
assert crt_tls_retry_alias.get("kind") == "PE32_RUNTIME_SHARED_BLOCK_ALIAS"
assert crt_tls_retry_alias.get("entry_kind") == "alias"
assert crt_tls_retry_alias.get("host_va") == "0x00542706"
assert crt_tls_retry_alias.get("size_bytes") == 79
assert crt_tls_retry_alias.get("instruction_count") == 103
assert crt_tls_retry_alias.get("catalog_span_verified") is True
assert crt_tls_retry_alias.get("bytes") == "837ddc0075e6c6460401830eff2b34bde0206401c1fe068bc7c1e00503f08975e4837de4ff757947e92bffffff6a406a20e85d76ffff59598945e085c074618d0cbde020640189018305c820640120"
assert crt_tls_retry_alias.get("branch_evidence") == [{
    "host_va": "0x00542706",
    "site_va": "0x005427C5",
    "bytes": "741b",
    "mnemonic": "je",
    "op_str": "0x5427e2",
    "target_va": "0x005427E2",
}]
assert crt_tls_retry_alias.get("runtime_evidence", {}).get("workflow_run_id") == 48356384780
assert crt_tls_retry_alias.get("runtime_evidence", {}).get("dispatch_fault_target") == "0x005427E2"

io_return_alias = next(
    row for row in shared_block_manifest.get("seeds", [])
    if row.get("va") == "0x00542CF6"
)
assert io_return_alias.get("kind") == "PE32_RUNTIME_CALL_RETURN_CONTINUATION_ALIAS"
assert io_return_alias.get("entry_kind") == "alias"
assert io_return_alias.get("host_va") == "0x00542A3C"
assert io_return_alias.get("size_bytes") == 13
assert io_return_alias.get("instruction_count") == 4
assert io_return_alias.get("bytes") == "59e83baaffff8b00e98d040000"
assert io_return_alias.get("branch_evidence") == [{
    "host_va": "0x00542A3C",
    "site_va": "0x00542DF7",
    "bytes": "e9fafeffff",
    "mnemonic": "jmp",
    "op_str": "0x542cf6",
    "target_va": "0x00542CF6",
}]
assert io_return_alias.get("call_return_evidence") == [{
    "host_va": "0x00542A3C",
    "site_va": "0x00542CF1",
    "bytes": "e867aaffff",
    "call_target_va": "0x0053D75D",
    "return_va": "0x00542CF6",
}]
assert io_return_alias.get("runtime_evidence", {}).get("workflow_run_id") == 48360103248
assert io_return_alias.get("runtime_evidence", {}).get("dispatch_fault_target") == "0x00542CF6"
assert "shared_block_vas +" in closure_lift

# The catalog rebuild consumes these JSON seed files. Keep seed generation
# earlier in the same step so a cache miss cannot invoke the disassembler
# with nonexistent --seed-functions / --seed-aliases paths.
seed_functions_write = 'Path("build/closure/startup-function-seeds.json").write_text'
seed_aliases_write = 'Path("build/closure/eh3-alias-seeds.json").write_text'
catalog_rebuild = 'CFG_CATALOG_REBUILD_FOR_SHARED_EPILOG_ALIASES=PASS'
assert closure_workflow.index(seed_aliases_write) < closure_workflow.index(catalog_rebuild)
assert closure_workflow.index(seed_functions_write) < closure_workflow.index(catalog_rebuild)
assert "if len(aliases) != 105 or len(starts) != 4:" in closure_workflow
assert "{ UINT32_C(0x0053F3E0), -0x04, 0x10 }" in seh_dispatch
assert "LOCKED_LOCAL_HANDLER = 0x0053F3E0u" in seh_test
assert "diagnostic.frame_minimum_offset == -4" in seh_test
assert "diagnostic.frame_maximum_offset_exclusive == 0x10" in seh_test
seh_runtime = Path("xbox360/win32_seh.c").read_text(encoding="utf-8")
seh_cpu = Path("xbox360/recomp_cpu.h").read_text(encoding="utf-8")
seh_bootstrap = Path("xbox360/pe32_bootstrap.c").read_text(encoding="utf-8")
assert "STRONGHOLD_WIN32_SEH_SCRATCH_BASE = 0x01F00000u" in seh_dispatch or "STRONGHOLD_WIN32_SEH_SCRATCH_BASE = 0x01F00000u" in Path("xbox360/win32_seh.h").read_text(encoding="utf-8")
assert "stronghold_win32_seh_walk_registration_chain(" in seh_runtime
assert "cpu->seh_scratch_top = context_va" in seh_runtime
assert "seh_scratch_base" in seh_cpu and "seh_scratch_top" in seh_cpu
assert "STRONGHOLD_WIN32_SEH_SCRATCH_BASE" in seh_bootstrap
assert "live_handler == 0x00400500u" in seh_test
assert "frame.scratch_top_after == frame.context_guest_va" in seh_test

crt_manifest = json.loads(Path("tools/recon/stronghold_hd_crt_seed_functions.json").read_text(encoding="utf-8"))
cpp_table = crt_manifest.get("cpp_init_table", {})
assert cpp_table.get("table_start_va") == "0x0055231C"
assert cpp_table.get("end_exclusive_va") == "0x00552728"
assert cpp_table.get("slot_count") == 259
assert cpp_table.get("target_count") == 258
assert len(cpp_table.get("target_vas", [])) == 258
assert len(set(cpp_table.get("target_vas", []))) == 258
assert cpp_table.get("table_bytes_sha256") == "f3855469de7f8df92253aad86c6e5c21b215b4f2bac70921ec0ad3c4f06fb03c"
print("FULL_CLOSURE_BOOT_POLICY_PASS: failed original-PE bootstrap stops before frame/input/render loop")
