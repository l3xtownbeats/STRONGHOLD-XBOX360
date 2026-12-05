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
    '--sdk-imports "$HOME/xsdk/imports/imports.txt"',
    "--xex build-xbox360/StrongholdHD.xex",
    "--title-id-cmake xbox360/title-id.cmake",
    'install -m 0644 build-xbox360/StrongholdHD.xex "$PACKAGE/StrongholdHD.xex"',
    "sha256sum build-xbox360/StrongholdHD.xex",
)
missing = [item for item in required if item not in workflow]
assert not missing, f"manual build workflow missing required safety checks: {missing}"
assert workflow.index("R101 and runtime contract") < workflow.index("Install toolchain build dependencies")
assert workflow.index("inspect_xex2.py") > workflow.index("Build Stronghold native XEX2")
assert workflow.index("--sdk-imports") > workflow.index("inspect_xex2.py")
assert workflow.index("--xex build-xbox360/StrongholdHD.xex") < workflow.index("Assemble Aurora folder package")

# One launch executable is part of the manual diagnostic package. Do not retain
# obsolete target aliases or the previous default.xex bootstrap probe.
assert workflow.count("--xex build-xbox360/StrongholdHD.xex") == 1
assert "StrongholdXbox360.xex" not in workflow
assert "default.xex" not in workflow
assert "StrongholdHD.xex" in workflow
print("PASS: manual build validates and packages exactly one StrongholdHD XEX under R101 and retail import inspection")
