#!/usr/bin/env bash
# Invoked only after release-lock has validated all G1-G9 run IDs.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
python3 "$ROOT/tools/release/milestone_runner.py" \
  --root "$ROOT" \
  --manifest "evidence/final-milestone.json" \
  --distribution-dir "$ROOT/release-assets" \
  --report "build/milestone-runner-report.json"
