#!/usr/bin/env python3
"""Compare the C TGX decoder against the pinned MIT reference export.

Usage: compare_tgx.py INPUT.tgx ORACLE_DIR C_OUTPUT.rgba
"""
import hashlib
import json
import struct
import sys
from pathlib import Path

if len(sys.argv) != 4:
    raise SystemExit("usage: compare_tgx.py INPUT.tgx ORACLE_DIR C_OUTPUT.rgba")

source_path, oracle_dir, c_path = map(Path, sys.argv[1:])
source = source_path.read_bytes()
source_sha = hashlib.sha256(source).hexdigest()
if len(source) < 8:
    raise SystemExit("TGX input is shorter than its 8-byte header")
width, height = struct.unpack_from("<II", source)
if width == 0 or height == 0 or width * height > 8 * 1024 * 1024:
    raise SystemExit(f"invalid or oversized TGX dimensions: {width}x{height}")

oracle_dir = Path(oracle_dir)
metadata = {}
for line in (oracle_dir / "source.txt").read_text(encoding="utf-8").splitlines():
    if "=" in line:
        key, value = line.split("=", 1)
        metadata[key] = value
if metadata.get("source_sha256") != source_sha:
    raise SystemExit("oracle source SHA-256 does not match the TGX input")
if metadata.get("reference_revision") != "8402c8ddd232739052ef1de059a031a7b59fdc90":
    raise SystemExit("oracle revision is not the pinned MIT reference")
if int(metadata.get("width", "-1")) != width or int(metadata.get("height", "-1")) != height:
    raise SystemExit("oracle dimensions do not match TGX input")

oracle_raw = (oracle_dir / "image.argb1555").read_bytes()
c_raw = c_path.read_bytes()
pixels = width * height
if len(oracle_raw) != pixels * 2 or len(c_raw) != pixels * 4:
    raise SystemExit("decoded output byte count does not match TGX dimensions")
if metadata.get("raw_argb1555_sha256") != hashlib.sha256(oracle_raw).hexdigest():
    raise SystemExit("oracle raw-pixel SHA-256 does not match source manifest")
if metadata.get("reference_repository") != "https://github.com/PodeCaradox/Gm1KonverterCrossPlatform" or metadata.get("reference_license") != "MIT":
    raise SystemExit("unexpected reference provenance or license")

mismatch_count = 0
first_mismatches = []
diff_pixels = bytearray()
for index in range(pixels):
    value = struct.unpack_from("<H", oracle_raw, index * 2)[0]
    expected = (((value >> 10) & 31) << 3,
                ((value >> 5) & 31) << 3,
                (value & 31) << 3,
                255 if value & 0x8000 else 0)
    offset = index * 4
    actual = tuple(c_raw[offset:offset + 4])
    if actual != expected:
        mismatch_count += 1
        if len(first_mismatches) < 32:
            first_mismatches.append({
                "pixel": index, "x": index % width, "y": index // width,
                "oracle_rgba": expected, "c_rgba": actual
            })
        diff_pixels.extend((255, 0, 0) if actual != expected else expected[:3])
    else:
        diff_pixels.extend(expected[:3])

if mismatch_count:
    ppm = f"P6\n{width} {height}\n255\n".encode("ascii") + bytes(diff_pixels)
    (oracle_dir / "c-vs-oracle-diff.ppm").write_bytes(ppm)

report = {
    "status": "PASS" if mismatch_count == 0 else "FAIL",
    "format": "TGX",
    "source": str(source_path.name),
    "source_bytes": len(source),
    "source_sha256": source_sha,
    "reference_repository": metadata["reference_repository"],
    "reference_revision": metadata["reference_revision"],
    "reference_license": metadata["reference_license"],
    "width": width,
    "height": height,
    "pixels_compared": pixels,
    "oracle_argb1555_sha256": hashlib.sha256(oracle_raw).hexdigest(),
    "c_rgba_sha256": hashlib.sha256(c_raw).hexdigest(),
    "pixel_mismatches": mismatch_count,
    "first_mismatches": first_mismatches,
    "diff_image": "c-vs-oracle-diff.ppm" if mismatch_count else None
}
(oracle_dir / "tgx-differential-report.json").write_text(
    json.dumps(report, indent=2) + "\n", encoding="utf-8")
print(json.dumps(report, indent=2))
raise SystemExit(0 if mismatch_count == 0 else 1)
