#!/usr/bin/env python3
from pathlib import Path

main = Path("xbox360/main.c").read_text(encoding="utf-8")
platform = Path("xbox360/platform_file.c").read_text(encoding="utf-8")
cmake = Path("xbox360/CMakeLists.txt").read_text(encoding="utf-8")

for forbidden in ("fopen(", "fread(", "fseek(", "ftell(", "fclose(", "opendir(", "readdir(", "closedir("):
    assert forbidden not in main, f"PC/POSIX file API remains in runtime main.c: {forbidden}"

for required in ("NtCreateFile(", "NtQueryInformationFile(", "NtReadFile(", "NtQueryDirectoryFile(", "NtClose("):
    assert required in platform, f"native kernel file API missing: {required}"

assert "platform_file.c" in cmake
assert "stronghold_platform_read_file(" in main
assert "stronghold_platform_visit_maps(" in main
print("PASS: runtime file access routes through xboxkrnl Nt* APIs")
