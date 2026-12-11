#!/usr/bin/env python3
from pathlib import Path

EXPECTED_XSDK_REV = "9e6de98f6b5d737bce0fecd2864edae94bdd2637"
XSDK_WORKFLOWS = (
    ".github/workflows/build-xbox360.yml",
    ".github/workflows/build-mission1.yml",
    ".github/workflows/fast-track.yml",
    ".github/workflows/pcrecomp-startup-closure-lift.yml",
)
for workflow_path in XSDK_WORKFLOWS:
    workflow_text = Path(workflow_path).read_text(encoding="utf-8")
    pin_rows = [line for line in workflow_text.splitlines() if line.startswith("  XSDK_REV: ")]
    assert pin_rows == [f"  XSDK_REV: {EXPECTED_XSDK_REV}"], (
        f"{workflow_path}: expected the same immutable XSDK revision in every build path; got {pin_rows}"
    )
    assert "#define MALLOC_ALIGNMENT 16" in workflow_text
    assert "#define MMAP_LEAD (MALLOC_ALIGNMENT - 2 * SIZE_SZ)" in workflow_text


install_guide = Path("tools/release/README_INSTALL.md").read_text(encoding="utf-8")
assert "Stronghold HD 1.11" in install_guide
assert "Stronghold.exe.bin" in install_guide
assert "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0" in install_guide
assert "Stronghold (2001)" not in install_guide

workflow = Path(".github/workflows/build-xbox360.yml").read_text(encoding="utf-8")
required = (
    "cancel-in-progress: false",
    "R101 and runtime contract — fail before toolchain work",
    "scan_console_safety.py --source-root xbox360 --readme README.md",
    "scan_runtime_contract.py --source-root xbox360",
    "inspect_xex2.py",
    "scan_console_safety.py",
    "--sdk-imports \"$HOME/xsdk/imports/imports.txt\"",
    "--xex build-xbox360/StrongholdHD.xex",
    "StrongholdHD.xex",
    "--title-id-cmake xbox360/title-id.cmake",
)
missing = [item for item in required if item not in workflow]
assert not missing, f"manual build workflow missing required safety checks: {missing}"
assert workflow.index("R101 and runtime contract") < workflow.index("Install toolchain build dependencies")
assert workflow.index("inspect_xex2.py") > workflow.index("Build Stronghold native XEX2")
assert workflow.index("--sdk-imports") > workflow.index("inspect_xex2.py")
assert workflow.count("--xex build-xbox360/StrongholdHD.xex") == 1
assert "default.xex" not in workflow
print("PASS: manual XEX build is fail-closed on R101 and retail import inspection")
print(f"PASS: all Xenon builds pin XSDK {EXPECTED_XSDK_REV} with the 16-byte VMX-safe allocator")
