#!/usr/bin/env python3
"""Host tests for the private GM1 runtime package gate."""
from __future__ import annotations

import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import zlib
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "tools" / "bake" / "package_gm1_runtime.py"


def fixture(path: Path, *, valid_crc: bool = True) -> None:
    width, height = 2, 2
    rgba = bytes(range(16))
    payload = struct.pack(">II", width, height) + rgba
    crc = zlib.crc32(payload) & 0xFFFFFFFF
    if not valid_crc:
        crc ^= 1
    path.write_bytes(struct.pack(">4sHHII", b"SHBE", 1, 2, 4, crc) + payload)


def main() -> None:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        source = root / "input.shbe"
        output = root / "package"
        fixture(source)
        result = subprocess.run(
            [sys.executable, str(SCRIPT), str(source), "--output-dir", str(output)],
            check=True, capture_output=True, text=True,
        )
        assert "GM1_RUNTIME_PACKAGE_PASS" in result.stdout
        runtime = output / "data" / "bake" / "tile_land8-atlas.shbe"
        manifest = runtime.with_name("tile_land8-atlas.manifest.json")
        assert runtime.read_bytes() == source.read_bytes()
        details = json.loads(manifest.read_text(encoding="utf-8"))
        assert details["runtime_path"] == "game:/data/bake/tile_land8-atlas.shbe"
        assert (details["width"], details["height"], details["pixels"]) == (2, 2, 4)
        assert details["sha256"] == hashlib.sha256(source.read_bytes()).hexdigest()
        archive = output.with_suffix(".zip")
        with zipfile.ZipFile(archive) as zf:
            names = set(zf.namelist())
            assert "data/bake/tile_land8-atlas.shbe" in names
            assert "data/bake/tile_land8-atlas.manifest.json" in names
            assert "INSTALL_RU.txt" in names
            assert "SHA256SUMS.txt" in names
            assert zf.read("data/bake/tile_land8-atlas.shbe") == source.read_bytes()

        bad = root / "bad.shbe"
        fixture(bad, valid_crc=False)
        failed = subprocess.run(
            [sys.executable, str(SCRIPT), str(bad), "--output-dir", str(root / "bad-package")],
            capture_output=True, text=True,
        )
        assert failed.returncode != 0
        assert "CRC32 mismatch" in failed.stderr

    print("PASS: GM1 runtime package path, manifest, checksum ZIP and CRC rejection")


if __name__ == "__main__":
    main()
