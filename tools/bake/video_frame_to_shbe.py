#!/usr/bin/env python3
"""Bake one frame from a SHA-256-locked HD video into a 1280x720 Xbox SHBE image.

The video is treated as a private, legally owned source asset. The source is never
modified or committed; only a still frame and non-content provenance are produced.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import subprocess
import sys
import zlib
from pathlib import Path, PurePosixPath

HEADER = struct.Struct(">4sHHII")
PREFIX = struct.Struct(">II")
MAGIC = b"SHBE"
VERSION = 1
KIND_RGBA8 = 2
WIDTH = 1280
HEIGHT = 720
MAX_SHBE_BYTES = 8 * 1024 * 1024
HASH_LINE = re.compile(r"^([0-9a-f]{64})[ \t]+\*?(.+)$")


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def verified_source(root: Path, manifest: Path, expected_manifest_sha: str,
                    relative: str) -> tuple[Path, str, str]:
    if not re.fullmatch(r"[0-9a-f]{64}", expected_manifest_sha):
        raise ValueError("expected manifest SHA-256 must be 64 lowercase hex characters")
    rel = PurePosixPath(relative)
    if rel.is_absolute() or not rel.parts or any(part in ("", ".", "..") for part in rel.parts):
        raise ValueError("source video path must be relative and traversal-free")
    root = root.resolve(strict=True)
    source = (root / Path(*rel.parts)).resolve(strict=True)
    if not source.is_relative_to(root) or not source.is_file():
        raise ValueError("source video is outside source root or is not a regular file")
    manifest = manifest.resolve(strict=True)
    if not manifest.is_relative_to(root):
        raise ValueError("SHA256SUMS.txt must be inside the private source root")
    raw = manifest.read_bytes()
    manifest_sha = sha256_bytes(raw)
    if manifest_sha != expected_manifest_sha:
        raise ValueError("SHA256SUMS.txt manifest digest mismatch")
    expected_source_sha = None
    seen: set[str] = set()
    for line_number, line in enumerate(raw.decode("utf-8").splitlines(), 1):
        match = HASH_LINE.fullmatch(line)
        if not match:
            raise ValueError(f"malformed SHA256SUMS.txt line {line_number}")
        digest, name = match.groups()
        if name in seen:
            raise ValueError(f"duplicate path in SHA256SUMS.txt: {name}")
        seen.add(name)
        if name == relative:
            expected_source_sha = digest
    if expected_source_sha is None:
        raise ValueError("source video is not listed in SHA256SUMS.txt")
    source_sha = sha256_file(source)
    if source_sha != expected_source_sha:
        raise ValueError("source video SHA-256 mismatch; refusing bake")
    return source, source_sha, manifest_sha


def run(command: list[str], *, timeout: int = 180) -> subprocess.CompletedProcess[bytes]:
    try:
        return subprocess.run(command, check=False, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, timeout=timeout)
    except FileNotFoundError as error:
        raise ValueError(f"required tool not found: {command[0]}") from error
    except subprocess.TimeoutExpired as error:
        raise ValueError(f"video tool timed out after {timeout} seconds") from error


def probe_video(source: Path) -> tuple[int, int]:
    result = run([
        "ffprobe", "-v", "error", "-select_streams", "v:0",
        "-show_entries", "stream=width,height", "-of", "json", str(source),
    ], timeout=30)
    if result.returncode != 0:
        raise ValueError("ffprobe failed: " + result.stderr.decode("utf-8", "replace")[-1200:])
    try:
        data = json.loads(result.stdout.decode("utf-8"))
        stream = data["streams"][0]
        width, height = int(stream["width"]), int(stream["height"])
    except (ValueError, KeyError, IndexError, TypeError, json.JSONDecodeError) as error:
        raise ValueError("ffprobe returned no valid video dimensions") from error
    if width < WIDTH or height < HEIGHT:
        raise ValueError(
            f"source is only {width}x{height}; minimum native source is {WIDTH}x{HEIGHT}; "
            "upscaling is intentionally disabled"
        )
    return width, height


def ffmpeg_version() -> str:
    result = run(["ffmpeg", "-version"], timeout=10)
    if result.returncode != 0:
        raise ValueError("unable to identify the FFmpeg decoder")
    return result.stdout.decode("utf-8", "replace").splitlines()[0]


def extract_frame(source: Path, timestamp: float) -> tuple[bytes, int, int, str]:
    source_width, source_height = probe_video(source)
    version = ffmpeg_version()
    filter_graph = (
        f"scale={WIDTH}:{HEIGHT}:force_original_aspect_ratio=decrease:flags=lanczos,"
        f"pad={WIDTH}:{HEIGHT}:(ow-iw)/2:(oh-ih)/2:color=0x101820"
    )
    result = run([
        "ffmpeg", "-v", "error", "-nostdin", "-i", str(source),
        "-ss", f"{timestamp:.6f}", "-map", "0:v:0", "-vf", filter_graph,
        "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgba", "pipe:1",
    ], timeout=180)
    expected_bytes = WIDTH * HEIGHT * 4
    if result.returncode != 0:
        raise ValueError("ffmpeg frame extraction failed: " +
                         result.stderr.decode("utf-8", "replace")[-1600:])
    if len(result.stdout) != expected_bytes:
        raise ValueError(
            f"ffmpeg produced {len(result.stdout)} RGBA bytes; expected {expected_bytes}"
        )
    return result.stdout, source_width, source_height, version


def encode_shbe(rgba: bytes) -> bytes:
    if len(rgba) != WIDTH * HEIGHT * 4:
        raise ValueError("RGBA frame byte count does not match 1280x720")
    payload = PREFIX.pack(WIDTH, HEIGHT) + rgba
    result = HEADER.pack(MAGIC, VERSION, KIND_RGBA8, WIDTH * HEIGHT,
                         zlib.crc32(payload) & 0xFFFFFFFF) + payload
    if len(result) > MAX_SHBE_BYTES:
        raise ValueError("SHBE exceeds the console runtime's 8 MiB file-read limit")
    return result


def atomic_write(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".tmp")
    temporary.write_bytes(data)
    temporary.replace(path)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--manifest-sha256", required=True)
    parser.add_argument("--source-video", "--source-image", dest="source_video", required=True,
                        help="manifest-verified video (.bik/.mp4/.avi) or still image (.png/.bmp/.jpg)")
    parser.add_argument("--timestamp", type=float, default=0.0)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    try:
        if args.timestamp < 0 or args.timestamp > 86400:
            raise ValueError("timestamp must be between 0 and 86400 seconds")
        output = args.output.resolve()
        if output.suffix.lower() != ".shbe":
            raise ValueError("output filename must end in .shbe")
        source, source_sha, manifest_sha = verified_source(
            args.source_root, args.manifest, args.manifest_sha256, args.source_video
        )
        rgba, source_width, source_height, decoder_version = extract_frame(
            source, args.timestamp
        )
        encoded = encode_shbe(rgba)
        atomic_write(output, encoded)
        provenance = {
            "format": "SHBE",
            "version": VERSION,
            "kind": "RGBA8_IMAGE",
            "width": WIDTH,
            "height": HEIGHT,
            "source_asset": args.source_video,
            "source_asset_bytes": source.stat().st_size,
            "source_asset_sha256": source_sha,
            "source_manifest_sha256": manifest_sha,
            "source_video_dimensions": [source_width, source_height],
            "frame_timestamp_seconds": args.timestamp,
            "scaling": "Lanczos downscale only; aspect ratio preserved; centered 0x101820 padding",
            "decoder": "FFmpeg",
            "decoder_version": decoder_version,
            "decoded_rgba_sha256": sha256_bytes(rgba),
            "output_sha256": sha256_bytes(encoded),
            "output_bytes": len(encoded),
        }
        sidecar = output.with_name(output.name + ".provenance.json")
        atomic_write(sidecar, (json.dumps(provenance, indent=2, sort_keys=True) + "\n").encode())
    except (OSError, UnicodeDecodeError, ValueError, struct.error,
            json.JSONDecodeError) as error:
        print(f"VIDEO_FRAME_SHBE_FAIL: {error}", file=sys.stderr)
        return 1

    print(
        f"VIDEO_FRAME_SHBE_PASS file={output.name} "
        f"dimensions={WIDTH}x{HEIGHT} source={source_width}x{source_height} "
        f"source_sha256={source_sha} output_sha256={sha256_bytes(encoded)}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
