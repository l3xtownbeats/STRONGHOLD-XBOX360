#!/usr/bin/env python3
"""Host contract test: run the exact smoke command used by CI."""
import subprocess
from pathlib import Path

WORKFLOW_COMMAND = "bash tools/smoke-first.sh format-inputs/tile_land8.gm1 format-inputs/spot-check.map"
workflow = Path(".github/workflows/fast-track.yml").read_text()
assert WORKFLOW_COMMAND in workflow, "Fast Track smoke invocation differs from host-tested command"
subprocess.run(["python3", "tools/tests/make_host_format_fixtures.py", "format-inputs"], check=True)
subprocess.run(WORKFLOW_COMMAND, shell=True, check=True)
print("SMOKE_CLI_CONTRACT_PASS")
