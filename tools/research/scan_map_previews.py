#!/usr/bin/env python3
"""Independent Sourcehold MAP-preview scan with image statistics; no visual-only verdicts.

Run with sourcehold-maps installed in the Python environment:
  python3 tools/research/scan_map_previews.py <map-root> <csv-output>
"""
from __future__ import annotations
import csv, hashlib, math, struct, sys, zlib
from pathlib import Path
from sourcehold.maps import Map as SourceholdMap

def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()

def entropy(hist):
    total = sum(hist)
    if not total: return 0.0
    return -sum((n/total)*math.log2(n/total) for n in hist if n)

def scan(path: Path):
    raw = path.read_bytes()
    if len(raw) < 20 or struct.unpack_from("<I", raw, 0)[0] != 0xffffffff:
        raise ValueError("invalid MAP magic/header")
    preview_size, raw_size, comp_size, crc = struct.unpack_from("<4I", raw, 4)
    if preview_size < 12 or preview_size - 12 != comp_size:
        raise ValueError("preview length fields inconsistent")
    start, end = 8, 8 + preview_size
    if end > len(raw): raise ValueError("preview range outside MAP")
    payload = raw[start + 12:end]
    if len(payload) != comp_size: raise ValueError("preview payload length mismatch")
    # Sourcehold owns the format codec; independently verify the parsed payload
    # and CRC after its own unpack path rather than guessing compression.
    m = SourceholdMap.Map().from_file(str(path))
    m.unpack()
    preview_bytes = bytes(m.preview.get_data())
    if len(preview_bytes) != raw_size: raise ValueError("Sourcehold preview decoded-size mismatch")
    if (zlib.crc32(preview_bytes) & 0xffffffff) != crc:
        raise ValueError("preview CRC mismatch")
    image = m.preview.get_image().convert("RGB")
    if image.size != (200, 200): raise ValueError(f"unexpected preview dimensions {image.size}")
    pixels = list(image.getdata())
    hist = image.histogram()
    gray = [round((r*299 + g*587 + b*114)/1000) for r,g,b in pixels]
    dx = sum(abs(gray[y*200+x] - gray[y*200+x-1]) for y in range(200) for x in range(1,200))
    dy = sum(abs(gray[y*200+x] - gray[(y-1)*200+x]) for y in range(1,200) for x in range(200))
    return {
        "map": path.name, "map_sha256": sha(raw), "preview_size_field": preview_size,
        "preview_raw_bytes": raw_size, "preview_compressed_bytes": comp_size,
        "preview_data_offset": 20, "description_offset": end,
        "preview_crc32": f"{crc:08x}", "preview_sha256": sha(preview_bytes),
        "image_sha256_rgb": sha(image.tobytes()), "width": 200, "height": 200,
        "unique_rgb": len(set(pixels)), "rgb_entropy_bits": round(entropy(hist), 6),
        "horizontal_gradient_sum": dx, "vertical_gradient_sum": dy,
    }

def main():
    if len(sys.argv) < 3: raise SystemExit("usage: scan_map_previews.py MAP_ROOT [MAP_ROOT ...] OUTPUT.csv")
    roots = [Path(arg) for arg in sys.argv[1:-1]]
    output = Path(sys.argv[-1])
    by_path = {}
    for root in roots:
        for path in root.rglob("*.map"):
            by_path[path.resolve()] = path
    maps = sorted(by_path.values())
    if not maps: raise SystemExit("no MAP files found")
    rows = [scan(p) for p in maps]
    fields = list(rows[0])
    with output.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=fields); writer.writeheader(); writer.writerows(rows)
    print(f"PREVIEW_SCAN_V1 maps={len(rows)} raw_bytes={sum(r['preview_raw_bytes'] for r in rows)}")
    print(f"PREVIEW_LAYOUT_V1 data_offset=20 description_offset_min={min(r['description_offset'] for r in rows)} description_offset_max={max(r['description_offset'] for r in rows)}")
    print("PREVIEW_IMAGE_STATS_V1: per-map RGB uniqueness, entropy and directional gradients written to CSV")
if __name__ == "__main__": main()
