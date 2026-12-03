#!/usr/bin/env python3
"""C1: decode only the MAP preview through the pinned Sourcehold preview codec.

The full Sourcehold Map parser also parses every directory section. That is
not required for C1 and rejects authentic Stronghold 1 section 1033 payloads.
This scanner deliberately isolates the preview subrecord (magic + preview
length + 12-byte compressed-section header + payload), then validates its
decompressed length, CRC, and 200x200 image dimensions.

Run after installing the repository-pinned sourcehold-maps dependency:
  python3 tools/research/scan_map_previews.py MAP_ROOT [MAP_ROOT ...] OUTPUT.csv
"""
from __future__ import annotations

import csv
import hashlib
import math
import struct
import sys
import zlib
from pathlib import Path

from sourcehold.maps.Preview import Preview
from sourcehold.structure_tools.Buffer import Buffer

EXPECTED_MAPS = 63
CSV_FIELDS = (
    "map", "relative_path", "status", "error", "map_sha256",
    "preview_size_field", "preview_raw_bytes", "preview_compressed_bytes",
    "preview_data_offset", "description_offset", "preview_crc32",
    "preview_sha256", "image_sha256_rgb", "width", "height",
    "unique_rgb", "rgb_entropy_bits", "horizontal_gradient_sum",
    "vertical_gradient_sum",
)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def entropy(histogram) -> float:
    total = sum(histogram)
    if not total:
        return 0.0
    return -sum((count / total) * math.log2(count / total)
                for count in histogram if count)


def scan(path: Path, relative_path: str = "") -> dict[str, object]:
    raw = path.read_bytes()
    if len(raw) < 20:
        raise ValueError("truncated MAP preview header")
    magic = struct.unpack_from("<I", raw, 0)[0]
    if magic != 0xFFFFFFFF:
        raise ValueError(f"invalid MAP magic 0x{magic:08x}")

    preview_size, raw_size, compressed_size, expected_crc = struct.unpack_from("<4I", raw, 4)
    if preview_size < 12:
        raise ValueError("preview_size is smaller than the 12-byte Sourcehold section header")
    if preview_size != 12 + compressed_size:
        raise ValueError("preview_size != 12 + compressed_size")
    preview_start = 8
    preview_end = preview_start + preview_size
    if preview_end > len(raw):
        raise ValueError("preview section extends beyond MAP file")

    # Parse the preview record only. Do not call Map.from_file()/Map.unpack():
    # those traverse unrelated game sections and fail on known SH1 section 1033.
    preview = Preview().from_buffer(Buffer(raw[preview_start:preview_end]))
    if preview.size_of() != preview_size:
        raise ValueError("Sourcehold preview parser consumed an unexpected section size")
    if preview.uncompressed_size != raw_size or preview.compressed_size != compressed_size:
        raise ValueError("Sourcehold preview header disagrees with outer MAP header")
    if preview.hash != expected_crc:
        raise ValueError("Sourcehold preview CRC field disagrees with outer MAP header")

    preview.unpack(force=True)
    preview_bytes = bytes(preview.get_data())
    if len(preview_bytes) != raw_size:
        raise ValueError("Sourcehold preview decoded-size mismatch")
    actual_crc = zlib.crc32(preview_bytes) & 0xFFFFFFFF
    if actual_crc != expected_crc:
        raise ValueError(f"preview CRC mismatch: expected={expected_crc:08x} actual={actual_crc:08x}")

    image = preview.get_image().convert("RGB")
    if image.size != (200, 200):
        raise ValueError(f"unexpected preview dimensions {image.size}; expected (200, 200)")
    rgb = image.tobytes()
    pixels = list(zip(rgb[0::3], rgb[1::3], rgb[2::3]))
    histogram = image.histogram()
    gray = [(r * 299 + g * 587 + b * 114 + 500) // 1000 for r, g, b in pixels]
    dx = sum(abs(gray[y * 200 + x] - gray[y * 200 + x - 1])
             for y in range(200) for x in range(1, 200))
    dy = sum(abs(gray[y * 200 + x] - gray[(y - 1) * 200 + x])
             for y in range(1, 200) for x in range(200))

    return {
        "map": path.name,
        "relative_path": relative_path or path.name,
        "status": "PASS",
        "error": "",
        "map_sha256": sha(raw),
        "preview_size_field": preview_size,
        "preview_raw_bytes": raw_size,
        "preview_compressed_bytes": compressed_size,
        "preview_data_offset": 20,
        "description_offset": preview_end,
        "preview_crc32": f"{expected_crc:08x}",
        "preview_sha256": sha(preview_bytes),
        "image_sha256_rgb": sha(rgb),
        "width": image.width,
        "height": image.height,
        "unique_rgb": len(set(pixels)),
        "rgb_entropy_bits": round(entropy(histogram), 6),
        "horizontal_gradient_sum": dx,
        "vertical_gradient_sum": dy,
    }


def discover(roots: list[Path]) -> list[tuple[Path, str]]:
    found: dict[Path, str] = {}
    for root in roots:
        if not root.is_dir():
            raise ValueError(f"MAP root is not a directory: {root}")
        for path in root.rglob("*"):
            if path.is_file() and path.suffix.lower() == ".map":
                resolved = path.resolve()
                try:
                    rel = path.relative_to(root).as_posix()
                except ValueError:
                    rel = path.name
                found.setdefault(resolved, f"{root.name}/{rel}")
    return sorted(((path, rel) for path, rel in found.items()),
                  key=lambda item: item[1].casefold())


def main(argv: list[str] | None = None) -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    if len(args) < 2:
        print("usage: scan_map_previews.py MAP_ROOT [MAP_ROOT ...] OUTPUT.csv", file=sys.stderr)
        return 2
    roots = [Path(value) for value in args[:-1]]
    output = Path(args[-1])
    try:
        maps = discover(roots)
    except (OSError, ValueError) as exc:
        print(f"PREVIEW_SCAN_BLOCKED: {exc}", file=sys.stderr)
        return 2

    rows: list[dict[str, object]] = []
    failures = 0
    for path, relative_path in maps:
        try:
            rows.append(scan(path, relative_path))
        except Exception as exc:  # retain a per-map failure row; do not hide later maps
            failures += 1
            try:
                digest = sha(path.read_bytes())
            except OSError:
                digest = ""
            rows.append({
                "map": path.name, "relative_path": relative_path, "status": "FAIL",
                "error": f"{type(exc).__name__}: {exc}", "map_sha256": digest,
            })

    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=CSV_FIELDS, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)

    total_raw = sum(int(row.get("preview_raw_bytes", 0) or 0)
                    for row in rows if row.get("status") == "PASS")
    print(f"PREVIEW_SCAN_V1 maps={len(rows)} failures={failures} raw_bytes={total_raw}")
    if rows:
        offsets = [int(row["description_offset"]) for row in rows
                   if row.get("status") == "PASS"]
        if offsets:
            print(f"PREVIEW_LAYOUT_V1 data_offset=20 description_offset_min={min(offsets)} description_offset_max={max(offsets)}")
    print("PREVIEW_IMAGE_STATS_V1: per-map RGB uniqueness, entropy and directional gradients written to CSV")
    if len(rows) != EXPECTED_MAPS:
        print(f"PREVIEW_SCAN_BLOCKED: expected {EXPECTED_MAPS} MAP files, found {len(rows)}", file=sys.stderr)
        return 2
    if failures:
        print(f"PREVIEW_SCAN_BLOCKED: {failures} of {len(rows)} MAP previews failed", file=sys.stderr)
        return 2
    print(f"PREVIEW_SCAN_PASS maps={len(rows)} failures=0")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
