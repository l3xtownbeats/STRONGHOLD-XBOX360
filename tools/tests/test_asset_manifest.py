#!/usr/bin/env python3
from __future__ import annotations

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

script = Path("tools/release/build_asset_manifest.py").resolve()
with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    source = root / "format-inputs"
    source.mkdir()
    payload = b"MAP fixture bytes\\x00\\x01"
    (source / "spot-check.map").write_bytes(payload)
    (source / "tile_land8.gm1").write_bytes(b"GM1 fixture")
    lock = root / "SOURCE_LOCK.json"
    lock.write_text(json.dumps({"repository_commit": "a" * 40}), encoding="utf-8")
    output = root / "manifest.json"
    subprocess.run([
        sys.executable, str(script), "--source-root", str(source),
        "--source-lock", str(lock), "--asset", "spot-check.map",
        "--asset", "tile_land8.gm1", "--output", str(output),
    ], check=True, capture_output=True, text=True)
    manifest = json.loads(output.read_text(encoding="utf-8"))
    assert manifest["source_lock_commit"] == "a" * 40
    assert manifest["manifest_scope"].startswith("selected CI format fixtures")
    assert [item["path"] for item in manifest["assets"]] == [
        "spot-check.map", "tile_land8.gm1"
    ]
    expected = hashlib.sha256(payload).hexdigest()
    assert manifest["assets"][0]["sha256"] == expected
    assert manifest["assets"][0]["size_bytes"] == len(payload)

    failed = subprocess.run([
        sys.executable, str(script), "--source-root", str(source),
        "--source-lock", str(lock), "--asset", "../outside",
        "--output", str(output),
    ], capture_output=True, text=True)
    assert failed.returncode == 1 and "traversal-free" in failed.stderr

print("PASS: asset manifest hashes selected files and rejects path traversal")
