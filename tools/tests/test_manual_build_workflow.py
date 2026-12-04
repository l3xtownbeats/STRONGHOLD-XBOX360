#!/usr/bin/env python3
from pathlib import Path

workflow = Path(".github/workflows/build-xbox360.yml").read_text(encoding="utf-8")
required = (
    "cancel-in-progress: false",
    "R101 and runtime contract — fail before toolchain work",
    "scan_console_safety.py --source-root xbox360 --readme README.md",
    "scan_runtime_contract.py --source-root xbox360",
    "inspect_xex2.py",
    "scan_console_safety.py",
    "--sdk-imports \"$HOME/xsdk/imports/imports.txt\"",
    "--xex build-xbox360/StrongholdXbox360.xex",
    "--xex build-xbox360/default.xex",
    "StrongholdXbox360.xex",
    "--title-id-cmake xbox360/title-id.cmake",
)
missing = [item for item in required if item not in workflow]
assert not missing, f"manual build workflow missing required safety checks: {missing}"
assert workflow.index("R101 and runtime contract") < workflow.index("Install toolchain build dependencies")
assert workflow.index("inspect_xex2.py") > workflow.index("Build Stronghold native XEX2")
assert workflow.index("scan_console_safety.py") > workflow.index("inspect_xex2.py")
assert workflow.index("--xex build-xbox360/StrongholdXbox360.xex") < workflow.index("--xex build-xbox360/default.xex")
print("PASS: manual XEX build is fail-closed on R101 and retail import inspection")
