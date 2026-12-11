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

# One production XEX identity across CMake, build workflows and package scripts.
# Historical filenames are deliberately assembled here so this test does not
# accidentally count its own forbidden-name literals as build outputs.
legacy_names = ("Stronghold" + "Xbox360.xex", "default" + ".xex")
cmake = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
assert cmake.count("add_executable(StrongholdHD ") == 1
assert 'OUTPUT_NAME "StrongholdHD"' in cmake
assert "xsdk_add_xex(\n  StrongholdHD\n" in cmake
assert "no alias/copy target exists" in cmake

build_paths = (
    ".github/workflows/build-xbox360.yml",
    ".github/workflows/build-mission1.yml",
    ".github/workflows/fast-track.yml",
    "tools/release/package_aurora.sh",
    "tools/release/package_distribution.sh",
    "tools/release/package_prerelease.sh",
)
for filename in build_paths:
    source = Path(filename).read_text(encoding="utf-8")
    assert "StrongholdHD.xex" in source, f"{filename}: canonical XEX name is missing"
    for legacy_name in legacy_names:
        assert legacy_name not in source, (
            f"{filename}: legacy executable alias {legacy_name} must not be built, staged or published"
        )

for filename in (".github/workflows/build-xbox360.yml", ".github/workflows/build-mission1.yml"):
    source = Path(filename).read_text(encoding="utf-8")
    assert 'install -m 0644 build-xbox360/StrongholdHD.xex "$PACKAGE/StrongholdHD.xex"' in source

print("PASS: fail-closed XEX2 build and retail import inspection")
print("PASS: exactly one canonical production executable: StrongholdHD.xex")
