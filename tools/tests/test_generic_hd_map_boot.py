#!/usr/bin/env python3
from pathlib import Path

cmake = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")
main = Path("xbox360/main.c").read_text(encoding="utf-8")
platform = Path("xbox360/platform_file.c").read_text(encoding="utf-8")
assert "STRONGHOLD_MISSION1_BOOT" not in cmake
assert "STRONGHOLD_MISSION1_BOOT" not in main
assert "mission1.map" not in main
assert '"game:/GameData/maps"' in platform
assert "stronghold_platform_visit_maps(try_map_preview_path, &load)" in main
assert "HD MAP CATALOG: FIRST VALID ORIGINAL MAP" in main
print("PASS: native preview scans the GameData/maps directory; no Mission-1-only filename")
