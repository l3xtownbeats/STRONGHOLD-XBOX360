#!/usr/bin/env python3
"""Reject public game payloads and enforce a single-executable Aurora folder."""
from __future__ import annotations

import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

FORBIDDEN_SUFFIXES = {".rar", ".r00", ".r01", ".7z", ".pak", ".gm1", ".tgx", ".map", ".bik", ".aud"}
result = subprocess.run(
    ["git", "ls-tree", "-r", "-z", "--full-tree", "HEAD"],
    check=True, stdout=subprocess.PIPE,
)
tracked = []
for raw in result.stdout.split(b"\0"):
    if raw:
        _, raw_path = raw.split(b"\t", 1)
        tracked.append(Path(raw_path.decode("utf-8", "strict")))
payloads = sorted(str(p) for p in tracked if p.suffix.lower() in FORBIDDEN_SUFFIXES)
if payloads:
    print("FAIL: proprietary game payloads are tracked in public Git:", file=sys.stderr)
    print("\n".join(payloads), file=sys.stderr)
    sys.exit(1)

for name in (
    "tools/release/package_distribution.sh",
    "tools/release/package_prerelease.sh",
    "tools/release/package_aurora.sh",
):
    script = Path(name).read_text(encoding="utf-8")
    if "StrongholdHD.xex" not in script:
        raise SystemExit(f"FAIL: release packager does not stage StrongholdHD.xex: {name}")

# Exercise the real Aurora packager: accept the canonical XEX, reject every
# alternate executable before creating a ZIP that could reach a console.
aurora_script = Path("tools/release/package_aurora.sh").resolve()
with tempfile.TemporaryDirectory(prefix="stronghold-aurora-policy-") as temp:
    root = Path(temp)
    title = root / "StrongholdHD"
    title.mkdir()
    primary = title / "StrongholdHD.xex"
    primary.write_bytes(b"XEX2-test-payload")
    archive = root / "StrongholdHD-Aurora.zip"

    subprocess.run(["bash", str(aurora_script), str(title), str(archive)], check=True)
    with zipfile.ZipFile(archive) as package:
        executable_entries = [
            entry for entry in package.namelist()
            if Path(entry).suffix.lower() in {".xex", ".xbe", ".elf", ".exe", ".dll", ".so"}
        ]
        if executable_entries != ["StrongholdHD/StrongholdHD.xex"]:
            raise SystemExit(f"FAIL: Aurora ZIP has unexpected executables: {executable_entries}")

    legacy_alias = "default" + ".xex"
    for alternate in ("StrongholdK2.xex", legacy_alias, "legacy.xbe", "helper.exe"):
        extra = title / alternate
        extra.write_bytes(b"forbidden executable")
        rejected = subprocess.run(
            ["bash", str(aurora_script), str(title), str(archive)],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        extra.unlink()
        if rejected.returncode == 0:
            raise SystemExit(f"FAIL: Aurora packager accepted alternate executable {alternate}")

print("PASS: public Git tree contains no game payloads; Aurora package contains exactly one StrongholdHD.xex")
