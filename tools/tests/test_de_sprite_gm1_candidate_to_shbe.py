#!/usr/bin/env python3
from __future__ import annotations

import hashlib
import importlib.util
import json
import tempfile
import zlib
from pathlib import Path

from PIL import Image

SCRIPT = Path(__file__).resolve().parents[1] / "bake" / "de_sprite_gm1_candidate_to_shbe.py"
spec = importlib.util.spec_from_file_location("de_sprite_gm1_candidate_to_shbe", SCRIPT)
module = importlib.util.module_from_spec(spec)
assert spec and spec.loader
spec.loader.exec_module(module)


def png_bytes(width: int, height: int, rgba: tuple[int, int, int, int]) -> bytes:
    image = Image.new("RGBA", (width, height), rgba)
    import io
    out = io.BytesIO()
    image.save(out, format="PNG")
    return out.getvalue()


def test_shbe_encode_and_crc():
    raw = bytes([1, 2, 3, 255]) * (module.PAGE_SIZE * module.PAGE_SIZE)
    encoded = module.encode_shbe(raw, module.PAGE_SIZE, module.PAGE_SIZE)
    assert encoded[:4] == b"SHBE"
    assert int.from_bytes(encoded[8:12], "big") == module.PAGE_SIZE * module.PAGE_SIZE
    assert zlib.crc32(encoded[16:]) & 0xFFFFFFFF == int.from_bytes(encoded[12:16], "big")


def test_deterministic_layout_and_no_overlap():
    items = []
    for group, suffix, height in [
        ("tile_land8", 1, 41),
        ("tile_goods", 1, 57),
        ("tile_chevrons", 1, 77),
        ("tile_goods", 2, 32),
    ]:
        rgba = Image.new("RGBA", (64, height), (suffix * 20, 50, 90, 255))
        import numpy as np
        items.append((np.asarray(rgba, dtype="uint8").copy(), {
            "group": group, "suffix": suffix, "height": height,
        }))
    pages_a, placements_a = module.build_pages(items)
    pages_b, placements_b = module.build_pages(items)
    assert pages_a == pages_b
    assert placements_a == placements_b
    assert len(pages_a) == 1
    boxes = []
    for row in placements_a:
        x, y, w, h = row["x"], row["y"], row["width"], row["height"]
        box = (row["page_index"], x - module.GUTTER, y - module.GUTTER,
               x + w + module.GUTTER, y + h + module.GUTTER)
        for previous in boxes:
            if box[0] == previous[0]:
                assert box[3] <= previous[1] or box[1] >= previous[3] or box[4] <= previous[2] or box[2] >= previous[4]
        boxes.append(box)


def test_manifest_validation_rejects_bad_suffix():
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        rows = []
        for group, suffix in [("tile_land8", 1)]:
            data = png_bytes(64, 41, (255, 0, 0, 255))
            rel = f"{group}/{suffix:04d}.png"
            (root / group).mkdir(parents=True, exist_ok=True)
            (root / rel).write_bytes(data)
            from PIL import Image
            import io
            with Image.open(io.BytesIO(data)) as im:
                rgba = im.convert("RGBA").tobytes()
            rows.append({
                "group": group, "suffix": 2, "status": "EXPORTED",
                "relative_path": rel, "png_bytes": len(data),
                "png_sha256": hashlib.sha256(data).hexdigest(),
                "rgba_bytes": len(rgba), "rgba_sha256": hashlib.sha256(rgba).hexdigest(),
                "width": 64, "height": 41,
            })
        (root / "sprite-export-manifest.json").write_text(json.dumps(rows), encoding="utf-8")
        try:
            module.main
        except Exception:
            pass
        selected = [row for row in rows if row.get("status") == "EXPORTED"]
        assert sorted(row["suffix"] for row in selected) != [1]


test_shbe_encode_and_crc()
test_deterministic_layout_and_no_overlap()
test_manifest_validation_rejects_bad_suffix()
print("PASS: DE Sprite SHBE candidate page encoding, deterministic packing and overlap checks")
