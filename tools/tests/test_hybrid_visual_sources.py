#!/usr/bin/env python3
"""Unit test for the hybrid Stronghold 1 + Definitive Edition visual selector."""
from __future__ import annotations

import hashlib
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT = Path("tools/bake/hybrid_visual_sources.py").resolve()


def write_tgx(path: Path, width: int = 1024, height: int = 768) -> bytes:
    path.parent.mkdir(parents=True, exist_ok=True)
    raw = struct.pack("<II", width, height) + b"TGX-fixture"
    path.write_bytes(raw)
    return raw


def write_png_header(path: Path, width: int = 3840, height: int = 2160) -> bytes:
    path.parent.mkdir(parents=True, exist_ok=True)
    raw = bytes((137,80,78,71,13,10,26,10)) + bytes(4) + b"IHDR" + struct.pack(">II", width, height) + bytes(13)
    path.write_bytes(raw)
    return raw


with tempfile.TemporaryDirectory(prefix="stronghold-hybrid-visuals-") as temporary:
    root = Path(temporary) / "sources"
    root.mkdir()

    from importlib.util import spec_from_file_location, module_from_spec
    spec = spec_from_file_location("hybrid_visual_sources", SCRIPT)
    module = module_from_spec(spec)
    assert spec.loader is not None
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)

    paths: dict[str, str] = {}
    for item in module.PAIRED_VISUALS:
        write_tgx(root / item.original)
        write_png_header(root / item.enhanced)
        paths[item.original] = hashlib.sha256((root / item.original).read_bytes()).hexdigest()
        paths[item.enhanced] = hashlib.sha256((root / item.enhanced).read_bytes()).hexdigest()

    for _, relative in module.ORIGINAL_KEEP:
        if relative not in paths:
            write_tgx(root / relative)
            paths[relative] = hashlib.sha256((root / relative).read_bytes()).hexdigest()

    for _, relative, _ in module.ORIGINAL_HD_BACKDROPS:
        write_tgx(root / relative, width=1920, height=1200)
        paths[relative] = hashlib.sha256((root / relative).read_bytes()).hexdigest()

    for _, relative, _ in module.ED_ONLY_VISUALS:
        write_png_header(root / relative)
        paths[relative] = hashlib.sha256((root / relative).read_bytes()).hexdigest()

    manifest_bytes = "".join(f"{digest}  {relative}\n" for relative, digest in sorted(paths.items())).encode()
    manifest = root / "SHA256SUMS.txt"
    manifest.write_bytes(manifest_bytes)
    manifest_sha = hashlib.sha256(manifest_bytes).hexdigest()
    output = Path(temporary) / "hybrid-visual-selection.json"

    command = [
        sys.executable, str(SCRIPT), "--source-root", str(root),
        "--manifest", str(manifest), "--manifest-sha256", manifest_sha,
        "--output", str(output),
    ]
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    assert result.returncode == 0, result.stdout + result.stderr
    report = json.loads(output.read_text(encoding="utf-8"))
    assert len(report["paired_visual_replacements"]) == len(module.PAIRED_VISUALS)
    assert all(item["selected"] == "definitive_edition_hd" for item in report["paired_visual_replacements"])
    assert len(report["original_sh1_assets_preserved"]) == len(module.ORIGINAL_KEEP)
    assert len(report["original_sh1_hd_backdrops"]) == len(module.ORIGINAL_HD_BACKDROPS)
    assert report["original_sh1_hd_backdrops"][0]["decision"] == "prefer_original_sh1"
    assert report["original_sh1_hd_backdrops"][0]["asset"]["width"] == 1920
    assert report["original_sh1_hd_backdrops"][0]["asset"]["height"] == 1200
    assert all(item["decision"] == "keep_original_sh1" for item in report["original_sh1_assets_preserved"])
    assert len(report["ed_only_hd_screens_not_substituted"]) == len(module.ED_ONLY_VISUALS)
    assert all(item["decision"] == "separate_ed_only_visual" for item in report["ed_only_hd_screens_not_substituted"])
    assert report["policy"]["original_frontend_ui_fonts_icons_buttons_and_tile_gm1_are_preserved"]

    bad = command.copy()
    bad[bad.index("--manifest-sha256") + 1] = "0" * 64
    rejected = subprocess.run(bad, capture_output=True, text=True, check=False)
    assert rejected.returncode == 1 and "manifest digest mismatch" in rejected.stderr

print("PASS: ED HD splash/victory/credits paired with original art; original UI and tile assets preserved")
