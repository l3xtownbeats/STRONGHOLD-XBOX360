#!/usr/bin/env bash
set -euo pipefail
ruby -e 'require "yaml"; d = YAML.load_file(".github/workflows/pcrecomp-startup-closure-lift.yml"); abort "CLOSURE_WORKFLOW_YAML_FAIL: top-level jobs missing" unless d.is_a?(Hash) && d["jobs"].is_a?(Hash) && d["jobs"].key?("lift-direct-call-closure"); puts "CLOSURE_WORKFLOW_YAML_PARSE_PASS jobs=#{d["jobs"].keys.join(",")}"'
if command -v go >/dev/null 2>&1; then
  mkdir -p "${RUNNER_TEMP:-/tmp}/actionlint-bin"
  GOBIN="${RUNNER_TEMP:-/tmp}/actionlint-bin" go install github.com/rhysd/actionlint/cmd/actionlint@latest
  "${RUNNER_TEMP:-/tmp}/actionlint-bin/actionlint" .github/workflows/pcrecomp-startup-closure-lift.yml
else
  echo "ACTIONLINT_UNAVAILABLE" >&2
  exit 1
fi

# The raw-80 x87 state helpers are production runtime code. Keep their stack,
# conversion, compare/status and exception-clear regressions in mandatory Gate-A.
cc -std=c17 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -Ixbox360 \
  xbox360/guest_memory.c xbox360/recomp_cpu.c xbox360/x87.c \
  xbox360/tests/test_x87.c -Wl,--gc-sections -o /tmp/test_x87_offline
/tmp/test_x87_offline

python3 -m py_compile tools/recon/audit_stronghold_media_assets.py
python3 tools/tests/test_full_closure_boot_policy.py
python3 tools/tests/test_stronghold_hd_shared_epilog_aliases.py
python3 tools/tests/test_full_closure_call_abi_diagnostics.py
python3 tools/tests/test_full_closure_post_dispatch_registers.py
python3 tools/tests/test_live_hle_import_coverage_ordinals.py

# Generated PCRecomp FS: accesses must use the bounded CPU helpers, not
# bypass them through generic guest-memory reads/writes. This also verifies
# FS:[0] write provenance used by the full-closure SEH diagnostics.
cc -std=c17 -Wall -Wextra -Werror -Ixbox360 \
  -Itools/experimental/pcrecomp_abi \
  xbox360/guest_memory.c xbox360/recomp_cpu.c \
  xbox360/recomp_dispatch.c xbox360/x87.c \
  tools/experimental/pcrecomp_abi/tests/test_pcrecomp_abi.c \
  -o /tmp/test_pcrecomp_abi_offline
/tmp/test_pcrecomp_abi_offline

# Sorted guest-VA dispatch is the runtime index used by the full translated
# closure. Exercise out-of-order code/import insertions, binary-search lookup,
# duplicate/full/not-found handling and removal in the mandatory host suite.
cc -std=c17 -Wall -Wextra -Werror -Ixbox360 \
  xbox360/guest_memory.c xbox360/recomp_cpu.c xbox360/recomp_dispatch.c \
  xbox360/tests/test_recomp_dispatch.c \
  -o /tmp/test_recomp_dispatch_offline
/tmp/test_recomp_dispatch_offline

COMMON=(
  -std=c17 -Wall -Wextra -Werror
  -ffunction-sections -fdata-sections
  -Ixbox360
  xbox360/win32_hle.c
  xbox360/guest_memory.c
  xbox360/guest_heap.c
  xbox360/recomp_cpu.c
  xbox360/recomp_call.c
  xbox360/recomp_dispatch.c
  xbox360/win32_imports.c
  xbox360/pe32_image.c
  xbox360/guest_module_registry.c
  xbox360/win32_seh.c
  xbox360/win32_seh_dispatch.c
)

cc "${COMMON[@]}" xbox360/tests/test_win32_hle.c \
  -Wl,--gc-sections -o /tmp/test_win32_hle_offline
/tmp/test_win32_hle_offline

# Exercise the PE bootstrap itself, including the exact Stronghold HD CRT
# static-lock bitmap and dense pre-entrypoint critical-section pool seeding.
cc "${COMMON[@]}" \
  xbox360/pe32_bootstrap.c \
  xbox360/pe32_loader.c \
  xbox360/guest_address_space.c \
  xbox360/win32_hle_runtime.c \
  xbox360/win32_hle_registry.c \
  xbox360/user32_hle.c \
  xbox360/ddraw_hle.c \
  xbox360/clock_hle.c \
  xbox360/monotonic_clock.c \
  xbox360/tests/test_pe32_bootstrap.c \
  -Wl,--gc-sections -o /tmp/test_pe32_bootstrap_offline
/tmp/test_pe32_bootstrap_offline

# CRT startup uses a burst of small private-heap allocations. This regression
# proves private-heap metadata does not falsely exhaust while guest bytes remain.
cc "${COMMON[@]}" xbox360/tests/test_win32_hle_heap.c \
  -Wl,--gc-sections -o /tmp/test_win32_hle_heap_offline
/tmp/test_win32_hle_heap_offline

# TLS allocation/get/set must preserve the Win32 stdcall ABI, reject invalid
# indices, and capture the exact caller return address used by the FlsAlloc
# fallback thunk during Stronghold CRT startup.
cc "${COMMON[@]}" xbox360/tests/test_win32_hle_tls.c \
  -Wl,--gc-sections -o /tmp/test_win32_hle_tls_offline
/tmp/test_win32_hle_tls_offline

cc "${COMMON[@]}" xbox360/tests/test_win32_hle_seh.c \
  -Wl,--gc-sections -o /tmp/test_win32_hle_seh_offline
/tmp/test_win32_hle_seh_offline

cc "${COMMON[@]}" \
  xbox360/user32_hle.c \
  xbox360/ddraw_hle.c \
  xbox360/win32_hle_registry.c \
  xbox360/clock_hle.c \
  xbox360/monotonic_clock.c \
  xbox360/tests/test_win32_hle_registry.c \
  -Wl,--gc-sections -o /tmp/test_win32_hle_registry_offline
/tmp/test_win32_hle_registry_offline

# Verify the host-input neutralization path with the USER32 message queue:
# Guide/system UI or controller disconnect must emit key-up and mouse-up.
cc "${COMMON[@]}" \
  xbox360/user32_hle.c \
  xbox360/ddraw_hle.c \
  xbox360/win32_hle_registry.c \
  xbox360/clock_hle.c \
  xbox360/monotonic_clock.c \
  xbox360/tests/test_user32_hle.c \
  -Wl,--gc-sections -o /tmp/test_user32_hle_offline
/tmp/test_user32_hle_offline

# Exercise the exact HD CRT read wrapper and its bounded 0x00535945 binary-mode
# lift against the real ReadFile HLE, including partial reads and EOF.
cc "${COMMON[@]}" \
  xbox360/win32_hle_registry.c \
  xbox360/user32_hle.c xbox360/ddraw_hle.c \
  xbox360/clock_hle.c xbox360/monotonic_clock.c \
  xbox360/stronghold_hd_resource_lifts.c \
  xbox360/tests/test_stronghold_hd_resource_lifts.c \
  -Wl,--gc-sections -o /tmp/test_stronghold_hd_resource_lifts_offline
/tmp/test_stronghold_hd_resource_lifts_offline

# Verify the legacy RTS command path follows the same stick contract as V6.
cc -std=c17 -Wall -Wextra -Werror -Ixbox360 \
  xbox360/rts_input.c xbox360/tests/test_rts_input.c \
  -o /tmp/test_rts_input_offline
/tmp/test_rts_input_offline

# Verify XAM gamepad samples become explicit Win32 keyboard/mouse/wheel events.
cc "${COMMON[@]}" \
  xbox360/user32_hle.c \
  xbox360/ddraw_hle.c \
  xbox360/win32_hle_registry.c \
  xbox360/clock_hle.c \
  xbox360/monotonic_clock.c \
  xbox360/gamepad_win32_adapter.c \
  xbox360/tests/test_gamepad_win32_adapter.c \
  -Wl,--gc-sections -o /tmp/test_gamepad_win32_adapter_offline
/tmp/test_gamepad_win32_adapter_offline

echo "PASS: offline COM/Winsock/DirectPlay HLE ABI and registry tests"

cc -std=c17 -Wall -Wextra -Werror -Ixbox360 \
  xbox360/title_data_path.c xbox360/tests/test_title_data_path.c \
  -o /tmp/test_title_data_path_offline
/tmp/test_title_data_path_offline

# Windows x86 EXCEPTION_RECORD/CONTEXT guest-layout materialization is a
# required, independently tested SEH primitive; it does not enable dispatch.
cc -std=c17 -Wall -Wextra -Werror -Ixbox360 \
  xbox360/guest_memory.c xbox360/recomp_cpu.c xbox360/recomp_call.c \
  xbox360/recomp_dispatch.c xbox360/win32_seh.c \
  xbox360/win32_seh_dispatch.c xbox360/tests/test_win32_seh.c \
  -o /tmp/test_win32_seh_offline
/tmp/test_win32_seh_offline

# Controller contract suite: legacy RTS axes and guest adapter arbitration.
# Controller regression gate also covers radial deadzone and Y-axis polarity.

# The native gameplay boundary must account for every command bit, including
# control-group recall/assignment; keep this dispatch contract in mandatory Gate-A.
cc -std=c17 -Wall -Wextra -Werror -Ixbox360 \
  xbox360/native_gameplay_bridge.c xbox360/tests/test_native_gameplay_bridge.c \
  -o /tmp/test_native_gameplay_bridge_offline
/tmp/test_native_gameplay_bridge_offline
