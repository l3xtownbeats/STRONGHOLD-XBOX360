#!/usr/bin/env python3
"""Bake the eight Stronghold 2001 root-menu button states into one private SHBE atlas.

The RLE decoder mirrors the pinned MIT TgxCodec token semantics. Proprietary
GM1 bytes and the derived atlas are not committed to this public repository.
"""
from __future__ import annotations
import argparse, hashlib, json, struct, sys, zlib
from pathlib import Path

HEADER = struct.Struct(">4sHHII")
PREFIX = struct.Struct(">II")
MAX_DIM = 8192
MAX_PIXELS = 8 * 1024 * 1024
MAX_SHBE = 8 * 1024 * 1024
UPSTREAM_REV = "8402c8ddd232739052ef1de059a031a7b59fdc90"
SOURCE_ARCHIVE_SHA = "6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82"
SOURCES = {
    "gm/icons_front_end.gm1": ("f6950a69ce2acea56b3c1479133201eb0846074d4d56453ed625e658e91010d1", 6, 74),
    "gm/interface_buttons.gm1": ("98fb83fa515868ff8db0edec5eda1eb56196dd67e914f64cda03a25e8619e8de", 1, 90),
}
# Sourcehold src/GUI/MainMenu.cpp, MAIN_MENU table: inactive frame and active frame.
BUTTONS = {
    "exit": ("gm/icons_front_end.gm1", 68, 69),
    "credits": ("gm/interface_buttons.gm1", 77, 78),
    "tutorial": ("gm/icons_front_end.gm1", 72, 73),
    "combat": ("gm/icons_front_end.gm1", 15, 16),
    "economy": ("gm/icons_front_end.gm1", 32, 33),
    "map_editor": ("gm/icons_front_end.gm1", 49, 50),
    "load_game": ("gm/icons_front_end.gm1", 66, 67),
    "settings": ("gm/interface_buttons.gm1", 88, 89),
}

def parse_gm1(raw: bytes, expected_type: int, expected_count: int):
    if len(raw) < 88 + 5120:
        raise ValueError("truncated GM1 fixed header/palette")
    count, kind = struct.unpack_from("<II", raw, 12)[0], struct.unpack_from("<I", raw, 20)[0]
    if count != expected_count or kind != expected_type:
        raise ValueError(f"GM1 identity mismatch type={kind} count={count}")
    offsets = 88 + 5120
    sizes = offsets + count * 4
    headers = sizes + count * 4
    data_start = headers + count * 16
    if data_start > len(raw):
        raise ValueError("GM1 tables exceed file")
    data_bytes = len(raw) - data_start
    result = []
    for i in range(count):
        off = struct.unpack_from("<I", raw, offsets + i * 4)[0]
        size = struct.unpack_from("<I", raw, sizes + i * 4)[0]
        w, h = struct.unpack_from("<HH", raw, headers + i * 16)
        if not w or not h or w > MAX_DIM or h > MAX_DIM or w * h > MAX_PIXELS:
            raise ValueError(f"invalid GM1 frame dimensions at entry {i}")
        if not size or off > data_bytes or size > data_bytes - off:
            raise ValueError(f"GM1 frame payload out of bounds at entry {i}")
        result.append({"index": i, "width": w, "height": h, "offset": data_start + off, "size": size})
    return result

def decode_rle(encoded: bytes, width: int, height: int):
    if not width or not height or width > MAX_DIM or height > MAX_DIM or width * height > MAX_PIXELS:
        raise ValueError("invalid TGX RLE dimensions")
    total = width * height
    rgba = bytearray(total * 4)
    cursor, pos, next_line, writes, newlines = 0, 0, width, 0, 0
    while cursor < len(encoded):
        token = encoded[cursor]
        cursor += 1
        kind, length = token >> 5, (token & 31) + 1
        if kind == 4:
            pos, next_line = next_line, next_line + width
            newlines += 1
            continue
        if kind == 1:
            pos += length
            continue
        # Literal stream, one repeated colour, or legacy unknown token (one colour).
        colors, repeats = (length, 1) if kind == 0 else (1, length) if kind == 2 else (1, 1)
        for _ in range(colors):
            if cursor + 2 > len(encoded):
                raise ValueError("truncated RGB1555 literal")
            p = encoded[cursor] | (encoded[cursor + 1] << 8)
            cursor += 2
            pixel = bytes(((p >> 10 & 31) << 3, (p >> 5 & 31) << 3, (p & 31) << 3, 255))
            for _ in range(repeats):
                if pos < total:
                    at = pos * 4
                    rgba[at:at + 4] = pixel
                    writes += 1
                pos += 1
    return bytes(rgba), {"literal_pixels_written": writes, "newline_tokens": newlines, "encoded_bytes": len(encoded)}

def encode_shbe(rgba: bytes, width: int, height: int):
    pixels = width * height
    if not width or not height or width > MAX_DIM or height > MAX_DIM or pixels > 0xffffffff or len(rgba) != pixels * 4:
        raise ValueError("invalid SHBE RGBA dimensions/length")
    payload = PREFIX.pack(width, height) + rgba
    crc = zlib.crc32(payload) & 0xffffffff
    raw = HEADER.pack(b"SHBE", 1, 2, pixels, crc) + payload
    if len(raw) > MAX_SHBE:
        raise ValueError(f"SHBE exceeds runtime file limit ({len(raw)} bytes)")
    return raw, {"width": width, "height": height, "pixels": pixels, "bytes": len(raw),
                 "crc32": f"{crc:08x}", "sha256": hashlib.sha256(raw).hexdigest()}

def bake(frontend: Path, interface: Path, out: Path, atlas_width: int = 1024):
    raw_sources, entries = {}, {}
    for name, path in (("gm/icons_front_end.gm1", frontend), ("gm/interface_buttons.gm1", interface)):
        raw = path.read_bytes()
        expected_sha, expected_type, expected_count = SOURCES[name]
        actual = hashlib.sha256(raw).hexdigest()
        if actual != expected_sha:
            raise ValueError(f"{name} SHA-256 mismatch: {actual}")
        raw_sources[name] = raw
        entries[name] = parse_gm1(raw, expected_type, expected_count)
    frames, decoded = {}, []
    for button, (name, inactive, active) in BUTTONS.items():
        frames[button] = {}
        for state, index in (("inactive", inactive), ("active", active)):
            entry = entries[name][index]
            raw = raw_sources[name]
            rgba, stats = decode_rle(raw[entry["offset"]:entry["offset"] + entry["size"]],
                                     entry["width"], entry["height"])
            frames[button][state] = {"source_file": name, "source_entry": index,
                "width": entry["width"], "height": entry["height"], "decode": stats}
            decoded.append((button, state, rgba, entry["width"], entry["height"]))
    if atlas_width <= 0 or atlas_width > MAX_DIM:
        raise ValueError("invalid atlas width")
    x = y = 1
    row_h = 0
    used_w = used_h = 1
    placements = []
    for button, state, rgba, w, h in decoded:
        if w + 2 > atlas_width:
            raise ValueError("frame cannot fit atlas width")
        if x + w + 1 > atlas_width:
            x, y, row_h = 1, y + row_h + 1, 0
        frames[button][state]["atlas_rect"] = {"x": x, "y": y, "width": w, "height": h}
        placements.append((rgba, w, h, x, y))
        x += w + 1
        row_h = max(row_h, h)
        used_w, used_h = max(used_w, x), max(used_h, y + h + 1)
    atlas = bytearray(used_w * used_h * 4)
    for rgba, w, h, x, y in placements:
        for row in range(h):
            src, dst = row * w * 4, ((y + row) * used_w + x) * 4
            atlas[dst:dst + w * 4] = rgba[src:src + w * 4]
    encoded, details = encode_shbe(bytes(atlas), used_w, used_h)
    out.mkdir(parents=True, exist_ok=True)
    image_path = out / "main-menu-buttons-atlas.shbe"
    image_path.write_bytes(encoded)
    manifest = {"format": "STRONGHOLD_MAIN_MENU_GM1_ATLAS_V1",
        "source_archive": "Stronghold HD.rar", "source_archive_sha256": SOURCE_ARCHIVE_SHA,
        "decoder": {"repository": "https://github.com/PodeCaradox/Gm1KonverterCrossPlatform",
            "revision": UPSTREAM_REV, "license": "MIT",
            "codec": "Gm1KonverterCrossPlatform.Core.Codecs.TgxCodec.Decode"},
        "source_files": {name: {"sha256": SOURCES[name][0], "data_type": SOURCES[name][1],
            "entry_count": SOURCES[name][2]} for name in raw_sources},
        "atlas": {"file": image_path.name, **details}, "buttons": frames,
        "limitations": ["16 inactive/active root-menu frames only; no animated glare frames or submenu atlases.",
            "This bake verifies GM1 parsing and reference-token decoding, not Xenos composition or console display."]}
    manifest_path = out / "main-menu-buttons-atlas.json"
    manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    sums = (f"{hashlib.sha256(image_path.read_bytes()).hexdigest()}  {image_path.name}\n"
            f"{hashlib.sha256(manifest_path.read_bytes()).hexdigest()}  {manifest_path.name}\n")
    (out / "SHA256SUMS.txt").write_text(sums, encoding="ascii")
    return manifest

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--frontend-gm1", type=Path, required=True)
    p.add_argument("--interface-buttons-gm1", type=Path, required=True)
    p.add_argument("--output-dir", type=Path, required=True)
    p.add_argument("--atlas-width", type=int, default=1024)
    a = p.parse_args()
    try:
        result = bake(a.frontend_gm1, a.interface_buttons_gm1, a.output_dir, a.atlas_width)
    except (OSError, ValueError, struct.error) as exc:
        print(f"MAIN_MENU_GM1_ATLAS_BAKE_FAIL: {exc}", file=sys.stderr)
        return 1
    atlas = result["atlas"]
    print(f"MAIN_MENU_GM1_ATLAS_BAKE_PASS frames=16 dimensions={atlas['width']}x{atlas['height']} "
          f"bytes={atlas['bytes']} sha256={atlas['sha256']}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
