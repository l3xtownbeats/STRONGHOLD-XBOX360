#!/usr/bin/env python3
from pathlib import Path
import re

main = Path("xbox360/main.c").read_text(encoding="utf-8")
platform = Path("xbox360/platform_file.c").read_text(encoding="utf-8")
cmake = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")

for forbidden in ("fopen(", "fread(", "fseek(", "ftell(", "fclose(", "opendir(", "readdir(", "closedir("):
    assert forbidden not in main, f"PC/POSIX file API remains in runtime main.c: {forbidden}"

for required in ("NtCreateFile(", "NtQueryInformationFile(", "NtReadFile(", "NtQueryDirectoryFile(", "NtClose("):
    assert required in platform, f"native kernel file API missing: {required}"

assert "platform_file.c" in cmake
assert "stronghold_platform_read_file(" in main
# The normal boot path must resolve the verified mission-1 filename directly.
# A directory scan would make the selected MAP depend on filesystem ordering
# and could silently preview mission0/custom content instead.
assert '"game:/data/maps/mission1.map"' in main
assert "load_mission_one_map_preview(" in main
assert "MISSION1_MAP_ROUTE=" in main
assert "BOOT_SCENE=MISSION1_MAP_PREVIEW_ONLY" in main
assert "stronghold_platform_visit_maps(" not in main
assert "static bool utf16_ascii_name(\n    const char *source" in platform
assert "const uint16_t low = (uint8_t)source[byte_offset]" in platform
assert re.search(
    r"const\s+uint16_t\s+high\s*=\s*\(uint16_t\)\(uint8_t\)source\[byte_offset\s*\+\s*1u\]\s*<<\s*8",
    platform,
), "UTF-16LE high-byte extraction must remain explicit and byte-safe"
assert "utf16_ascii_name((const char *)entry->file_name, name_bytes" in platform
print("PASS: runtime file access uses Nt* APIs and byte-safe UTF-16LE directory decoding")
