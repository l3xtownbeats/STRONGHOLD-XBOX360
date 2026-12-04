#!/usr/bin/env python3
"""Verify lossless GM1 atlas repacking against per-record decoder RGBA output."""
from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

from PIL import Image


def verify(manifest_path: Path, atlas_path: Path, group_dir: Path) -> dict:
    manifest_raw = manifest_path.read_bytes()
    manifest = json.loads(manifest_raw.decode("utf-8"))
    if not isinstance(manifest, dict):
        raise ValueError("atlas manifest must be a JSON object")

    width = manifest.get("atlas_width")
    height = manifest.get("atlas_height")
    entries = manifest.get("entries")
    records = manifest.get("records")
    expected_pixels = manifest.get("pixels")
    if any(not isinstance(v, int) or isinstance(v, bool) or v <= 0
           for v in (width, height, records, expected_pixels)):
        raise ValueError("manifest dimensions, records and pixels must be positive integers")
    if not isinstance(entries, list) or len(entries) != records:
        raise ValueError("manifest entry count does not match records")

    image = Image.open(atlas_path).convert("RGBA")
    if image.size != (width, height):
        raise ValueError(
            f"atlas dimensions mismatch: manifest={width}x{height}, image={image.width}x{image.height}"
        )

    canvas = image.tobytes()
    occupied = bytearray(width * height)
    seen_groups: set[int] = set()
    compared_pixels = 0

    for entry in entries:
        if not isinstance(entry, dict):
            raise ValueError("atlas entry must be an object")
        group = entry.get("group")
        x, y = entry.get("x"), entry.get("y")
        w, h = entry.get("width"), entry.get("height")
        digest = entry.get("source_rgba_sha256")
        if any(not isinstance(v, int) or isinstance(v, bool)
               for v in (group, x, y, w, h)):
            raise ValueError("atlas entry geometry must use integers")
        if group < 0 or group >= records or group in seen_groups:
            raise ValueError(f"duplicate or out-of-range GM1 group {group}")
        if x < 0 or y < 0 or w <= 0 or h <= 0 or x + w > width or y + h > height:
            raise ValueError(f"GM1 group {group} is clipped or outside the atlas")
        if not isinstance(digest, str) or len(digest) != 64:
            raise ValueError(f"GM1 group {group} has invalid source SHA-256")

        raw_path = group_dir / f"c_group_{group:04d}.rgba"
        raw = raw_path.read_bytes()
        if len(raw) != w * h * 4:
            raise ValueError(f"GM1 group {group} RGBA byte count mismatch")
        if hashlib.sha256(raw).hexdigest() != digest:
            raise ValueError(f"GM1 group {group} source RGBA SHA-256 mismatch")

        for row in range(h):
            pixel_start = (y + row) * width + x
            if any(occupied[pixel_start:pixel_start + w]):
                raise ValueError(f"GM1 group {group} overlaps another atlas record")
            occupied[pixel_start:pixel_start + w] = bytes([1]) * w

            atlas_start = pixel_start * 4
            atlas_end = atlas_start + w * 4
            source_start = row * w * 4
            source_end = source_start + w * 4
            if canvas[atlas_start:atlas_end] != raw[source_start:source_end]:
                raise ValueError(f"GM1 group {group} atlas pixels differ from decoder RGBA")

        seen_groups.add(group)
        compared_pixels += w * h

    if len(seen_groups) != records or seen_groups != set(range(records)):
        raise ValueError("GM1 groups are not a complete contiguous record set")
    if compared_pixels != expected_pixels:
        raise ValueError(
            f"manifest pixel total mismatch: expected={expected_pixels}, actual={compared_pixels}"
        )

    return {
        "groups": len(seen_groups),
        "pixels": compared_pixels,
        "atlas_width": width,
        "atlas_height": height,
        "atlas_rgba_sha256": hashlib.sha256(canvas).hexdigest(),
        "manifest_sha256": hashlib.sha256(manifest_raw).hexdigest(),
        "pixel_mismatches": 0,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--atlas", type=Path, required=True)
    parser.add_argument("--group-dir", type=Path, required=True)
    args = parser.parse_args()
    try:
        result = verify(args.manifest, args.atlas, args.group_dir)
    except (OSError, UnicodeDecodeError, json.JSONDecodeError, ValueError) as exc:
        print(f"GM1_ATLAS_VERIFY_FAIL: {exc}", file=sys.stderr)
        return 1
    print(
        "GM1_ATLAS_VERIFY_PASS "
        + " ".join(f"{key}={value}" for key, value in result.items())
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
