#!/usr/bin/env python3
from __future__ import annotations

import hashlib
import json
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

SCRIPT = Path("tools/bake/video_frame_to_shbe.py").resolve()
FFMPEG = shutil.which("ffmpeg")
FFPROBE = shutil.which("ffprobe")

if not FFMPEG or not FFPROBE:
    print("SKIP: ffmpeg/ffprobe unavailable; CI installs ffmpeg for this test")
    raise SystemExit(0)

with tempfile.TemporaryDirectory(prefix="stronghold-video-shbe-test-") as temporary:
    root = Path(temporary)
    source_rel = "data/binks/test-background.avi"
    source = root / source_rel
    source.parent.mkdir(parents=True)
    made = subprocess.run(
        [FFMPEG, "-v", "error", "-f", "lavfi", "-i",
         "color=c=0x336699:s=1600x900:r=1", "-frames:v", "1",
         "-c:v", "mpeg4", str(source)],
        capture_output=True, check=False,
    )
    assert made.returncode == 0, made.stderr.decode("utf-8", "replace")

    original_source_bytes = source.read_bytes()
    source_sha = hashlib.sha256(original_source_bytes).hexdigest()
    manifest_raw = f"{source_sha}  {source_rel}\n".encode()
    manifest = root / "SHA256SUMS.txt"
    manifest.write_bytes(manifest_raw)
    manifest_sha = hashlib.sha256(manifest_raw).hexdigest()
    output = root / "bake" / "frontend-background-720p.shbe"

    command = [
        sys.executable, str(SCRIPT),
        "--source-root", str(root),
        "--manifest", str(manifest),
        "--manifest-sha256", manifest_sha,
        "--source-video", source_rel,
        "--timestamp", "0",
        "--output", str(output),
    ]
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    assert result.returncode == 0, result.stdout + result.stderr

    encoded = output.read_bytes()
    assert encoded[:4] == b"SHBE"
    assert struct.unpack_from(">HHII", encoded, 4) == (
        1, 2, 1280 * 720, zlib.crc32(encoded[16:]) & 0xFFFFFFFF
    )
    assert struct.unpack_from(">II", encoded, 16) == (1280, 720)
    assert len(encoded) == 16 + 8 + 1280 * 720 * 4

    metadata = json.loads(
        output.with_name(output.name + ".provenance.json").read_text()
    )
    assert metadata["source_asset_sha256"] == source_sha
    assert metadata["source_manifest_sha256"] == manifest_sha
    assert metadata["source_video_dimensions"] == [1600, 900]
    assert metadata["width"] == 1280 and metadata["height"] == 720

    wrong_manifest = command.copy()
    wrong_manifest[wrong_manifest.index("--manifest-sha256") + 1] = "0" * 64
    wrong_manifest[wrong_manifest.index("--output") + 1] = str(root / "bad.shbe")
    rejected = subprocess.run(wrong_manifest, capture_output=True, text=True, check=False)
    assert rejected.returncode == 1
    assert "manifest digest mismatch" in rejected.stderr

    (root / source_rel).write_bytes(b"tampered")
    tampered = subprocess.run(command, capture_output=True, text=True, check=False)
    assert tampered.returncode == 1
    assert "source video SHA-256 mismatch" in tampered.stderr
    source.write_bytes(original_source_bytes)

    # A manifest-locked still PNG uses the same scale/letterbox path.
    still_png = root / "data/binks/hd-background.png"
    still = subprocess.run(
        [FFMPEG, "-v", "error", "-i", str(source), "-frames:v", "1", str(still_png)],
        capture_output=True, check=False,
    )
    assert still.returncode == 0, still.stderr.decode("utf-8", "replace")
    still_sha = hashlib.sha256(still_png.read_bytes()).hexdigest()
    combined_manifest_raw = (
        f"{source_sha}  {source_rel}\n"
        f"{still_sha}  data/binks/hd-background.png\n"
    ).encode()
    combined_manifest = root / "VISUAL-SHA256SUMS.txt"
    combined_manifest.write_bytes(combined_manifest_raw)
    still_command = command.copy()
    still_command[still_command.index("--manifest") + 1] = str(combined_manifest)
    still_command[still_command.index("--manifest-sha256") + 1] = hashlib.sha256(combined_manifest_raw).hexdigest()
    still_command[still_command.index("--source-video")] = "--source-image"
    still_command[still_command.index("--source-image") + 1] = "data/binks/hd-background.png"
    still_command[still_command.index("--output") + 1] = str(root / "bake" / "image-background.shbe")
    still_result = subprocess.run(still_command, capture_output=True, text=True, check=False)
    assert still_result.returncode == 0, still_result.stdout + still_result.stderr
    still_meta = json.loads(
        (root / "bake" / "image-background.shbe.provenance.json").read_text()
    )
    assert still_meta["source_asset"] == "data/binks/hd-background.png"
    assert still_meta["source_asset_sha256"] == still_sha

    # Low-resolution sources must never be silently enlarged.
    low_source = root / "data/binks/low.avi"
    low = subprocess.run(
        [FFMPEG, "-v", "error", "-f", "lavfi", "-i",
         "color=c=red:s=640x360:r=1", "-frames:v", "1",
         "-c:v", "mpeg4", str(low_source)],
        capture_output=True, check=False,
    )
    assert low.returncode == 0, low.stderr.decode("utf-8", "replace")
    low_sha = hashlib.sha256(low_source.read_bytes()).hexdigest()
    low_manifest_raw = f"{low_sha}  data/binks/low.avi\n".encode()
    low_manifest = root / "LOW-SHA256SUMS.txt"
    low_manifest.write_bytes(low_manifest_raw)
    low_command = command.copy()
    low_command[low_command.index("--manifest") + 1] = str(low_manifest)
    low_command[low_command.index("--manifest-sha256") + 1] = hashlib.sha256(low_manifest_raw).hexdigest()
    low_command[low_command.index("--source-video") + 1] = "data/binks/low.avi"
    low_command[low_command.index("--output") + 1] = str(root / "low.shbe")
    rejected = subprocess.run(low_command, capture_output=True, text=True, check=False)
    assert rejected.returncode == 1
    assert "upscaling is intentionally disabled" in rejected.stderr

print("PASS: HD video frame bake, source manifest lock, SHBE CRC and no-upscale policy")
