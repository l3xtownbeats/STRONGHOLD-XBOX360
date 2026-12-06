#!/usr/bin/env bash
set -euo pipefail

python3 -m py_compile tools/recon/audit_stronghold_media_assets.py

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
)

cc "${COMMON[@]}" xbox360/tests/test_win32_hle.c \
  -Wl,--gc-sections -o /tmp/test_win32_hle_offline
/tmp/test_win32_hle_offline

cc "${COMMON[@]}" \
  xbox360/user32_hle.c \
  xbox360/ddraw_hle.c \
  xbox360/win32_hle_registry.c \
  xbox360/clock_hle.c \
  xbox360/monotonic_clock.c \
  xbox360/tests/test_win32_hle_registry.c \
  -Wl,--gc-sections -o /tmp/test_win32_hle_registry_offline
/tmp/test_win32_hle_registry_offline

echo "PASS: offline COM/Winsock/DirectPlay HLE ABI and registry tests"
