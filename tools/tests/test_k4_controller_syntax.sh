#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
cc -std=c17 -Wall -Wextra -Werror -fsyntax-only \
  -Ixbox360/tests/fakes -Ixbox360 \
  xbox360/k4_frame.c \
  xbox360/gamepad_state.c \
  xbox360/pad_commands.c \
  xbox360/camera.c \
  xbox360/map_projection.c \
  xbox360/map_tiles.c
echo "K4_CONTROLLER_SYNTAX_PASS: SDL3/XSDK host stubs + C17 -Wall -Wextra -Werror"
