#!/usr/bin/env python3
from __future__ import annotations

import hashlib
import importlib.util
import struct
import zlib
from pathlib import Path

import numpy as np

SCRIPT = Path(__file__).resolve().parents[1] / "bake" / "de_sprite_gm1_candidate_to_shbe.py"
spec = importlib.util.spec_from_file_location("de_sprite_gm1_candidate_to_shbe", SCRIPT)
module = importlib.util.module_from_spec(spec)
assert spec and spec.loader
spec.loader.exec_module(module)


def make_manifest_rows():
    rows = []
    for group, values in module.GROUPS.items():
        for suffix in range(1, values["count"] + 1):
            rows.append({
                "group": group,
                "suffix": suffix,
                "status": "EXPORTED",
                "relative_path": f"{group}/{suffix:04d}.png",
            })
    return rows


def test_shbe_encode_and_crc():
    raw = bytes([1, 2, 3, 255]) * (module.PAGE_SIZE * module.PAGE_SIZE)
    encoded = module.encode_shbe(raw, module.PAGE_SIZE, module.PAGE_SIZE)
    magic, version, kind, pixels, crc = module.SHBE_HEADER.unpack_from(encoded, 0)
    width, height = module.SHBE_PREFIX.unpack_from(encoded, 16)
    assert (magic, version, kind) == (b"SHBE", 1, module.SHBE_KIND_RGBA8)
    assert (pixels, width, height) == (
        module.PAGE_SIZE * module.PAGE_SIZE,
        module.PAGE_SIZE,
        module.PAGE_SIZE,
    )
    assert encoded[24:] == raw  # byte-exact RGBA order and alpha preservation
    assert zlib.crc32(encoded[16:]) & 0xFFFFFFFF == crc
    assert len(encoded) == 16 + 8 + module.PAGE_SIZE * module.PAGE_SIZE * 4


def test_complete_manifest_accepts_and_orders_exact_groups():
    source = make_manifest_rows()
    # Reverse input order to prove canonical output order is independent of file order.
    result = module.validate_manifest_rows(list(reversed(source)))
    assert len(result) == 2056
    assert result[0]["group"] == "tile_land8" and result[0]["suffix"] == 1
    assert result[511]["group"] == "tile_land8" and result[511]["suffix"] == 512
    assert result[512]["group"] == "tile_chevrons" and result[512]["suffix"] == 1
    assert result[-1]["group"] == "tile_goods" and result[-1]["suffix"] == 1032


def test_manifest_rejects_missing_duplicate_extra_and_non_exported_rows():
    source = make_manifest_rows()

    missing = source[:-1]
    try:
        module.validate_manifest_rows(missing)
    except ValueError as exc:
        assert "record count" in str(exc)
    else:
        raise AssertionError("manifest with missing sprite must fail")

    duplicate = make_manifest_rows()
    duplicate[1]["suffix"] = 1
    try:
        module.validate_manifest_rows(duplicate)
    except ValueError as exc:
        assert "duplicate Sprite manifest key" in str(exc)
    else:
        raise AssertionError("duplicate sprite suffix must fail")

    extra_group = make_manifest_rows()
    extra_group[0]["group"] = "tile_unknown"
    try:
        module.validate_manifest_rows(extra_group)
    except ValueError as exc:
        assert "unapproved Sprite group" in str(exc)
    else:
        raise AssertionError("unknown Sprite group must fail")

    unexported = make_manifest_rows()
    unexported[0]["status"] = "DECODE_ERROR"
    try:
        module.validate_manifest_rows(unexported)
    except ValueError as exc:
        assert "not EXPORTED" in str(exc)
    else:
        raise AssertionError("unexported Sprite record must fail")


def test_full_six_group_audit_selects_only_three_provenance_groups():
    rows = make_manifest_rows()
    extra = {
        "tile_sea8": 1159,
        "tile_cliffs": 65,
        "tile_land3": 195,
    }
    for group, count in extra.items():
        # Extra DE groups retain native sparse Sprite suffix IDs; they are
        # audited for identity/count but are not promoted into dense GM1 ranges.
        for suffix in range(1000, 1000 + count):
            rows.append({
                "group": group,
                "suffix": suffix,
                "status": "EXPORTED",
                "relative_path": f"{group}/{suffix:04d}.png",
            })
    result = module.validate_manifest_rows(rows)
    assert len(result) == 2056
    assert {row["group"] for row in result} == set(module.GROUPS)
    assert all(row["group"] not in module.EXTRA_AUDIT_GROUPS for row in result)


def test_manifest_rejects_bool_and_out_of_range_suffix():
    source = make_manifest_rows()
    source[0]["suffix"] = True
    try:
        module.validate_manifest_rows(source)
    except ValueError as exc:
        assert "non-integer suffix" in str(exc)
    else:
        raise AssertionError("bool is not a valid integer suffix")

    source = make_manifest_rows()
    source[0]["suffix"] = 9999
    try:
        module.validate_manifest_rows(source)
    except ValueError as exc:
        assert "out of range" in str(exc)
    else:
        raise AssertionError("out-of-range Sprite suffix must fail")


def test_deterministic_layout_rollover_and_no_overlap():
    items = []
    for suffix in range(1, 151):
        height = 100
        rgba = np.zeros((height, 64, 4), dtype=np.uint8)
        rgba[:, :, :] = [suffix % 255, 50, 90, 255]
        items.append((rgba, {
            "group": "tile_land8",
            "suffix": suffix,
            "height": height,
        }))

    pages_a, placements_a = module.build_pages(items)
    pages_b, placements_b = module.build_pages(items)
    assert pages_a == pages_b
    assert placements_a == placements_b
    assert len(pages_a) == 2
    assert len(placements_a) == 150
    assert {row["suffix"] for row in placements_a} == set(range(1, 151))
    assert all(row["width"] == 64 and row["height"] == 100 for row in placements_a)

    boxes = []
    for row in placements_a:
        x0 = row["x"] - module.GUTTER
        y0 = row["y"] - module.GUTTER
        x1 = x0 + row["width"] + 2 * module.GUTTER
        y1 = y0 + row["height"] + 2 * module.GUTTER
        assert x0 >= 0 and y0 >= 0 and x1 <= module.PAGE_SIZE and y1 <= module.PAGE_SIZE
        box = (row["page_index"], x0, y0, x1, y1)
        for previous in boxes:
            if box[0] == previous[0]:
                assert (
                    box[3] <= previous[1] or box[1] >= previous[3]
                    or box[4] <= previous[2] or box[2] >= previous[4]
                )
        boxes.append(box)


def test_load_and_verify_sprite_binds_png_and_rgba_hashes():
    from PIL import Image
    import tempfile

    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        (root / "tile_land8").mkdir()
        path = root / "tile_land8" / "0001.png"
        image = Image.new("RGBA", (64, 41), (40, 100, 160, 255))
        image.save(path, format="PNG")
        png = path.read_bytes()
        rgba = image.tobytes()
        row = {
            "group": "tile_land8",
            "suffix": 1,
            "status": "EXPORTED",
            "relative_path": "tile_land8/0001.png",
            "png_bytes": len(png),
            "png_sha256": hashlib.sha256(png).hexdigest(),
            "width": 64,
            "height": 41,
            "rgba_bytes": len(rgba),
            "rgba_sha256": hashlib.sha256(rgba).hexdigest(),
        }
        loaded, metadata = module.load_and_verify_sprite(root, row)
        assert loaded.shape == (41, 64, 4)
        assert metadata["suffix"] == 1
        row["png_sha256"] = "0" * 64
        try:
            module.load_and_verify_sprite(root, row)
        except ValueError as exc:
            assert "PNG size/SHA-256 mismatch" in str(exc)
        else:
            raise AssertionError("tampered PNG digest must fail")


test_shbe_encode_and_crc()
test_complete_manifest_accepts_and_orders_exact_groups()
test_manifest_rejects_missing_duplicate_extra_and_non_exported_rows()
test_full_six_group_audit_selects_only_three_provenance_groups()
test_manifest_rejects_bool_and_out_of_range_suffix()
test_deterministic_layout_rollover_and_no_overlap()
test_load_and_verify_sprite_binds_png_and_rgba_hashes()
print("PASS: DE Sprite SHBE candidate validation, deterministic packing, rollover and SHA/CRC checks")
