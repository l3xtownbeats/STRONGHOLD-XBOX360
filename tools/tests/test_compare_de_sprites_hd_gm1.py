#!/usr/bin/env python3
"""Synthetic tests for GM1 header parsing and image comparison metrics."""
from __future__ import annotations

import importlib.util
import struct
import tempfile
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "compare_de_sprites_hd_gm1.py"
spec = importlib.util.spec_from_file_location("compare_de_sprites_hd_gm1", SCRIPT)
module = importlib.util.module_from_spec(spec)
assert spec and spec.loader
spec.loader.exec_module(module)


def make_type5_gm1(path: Path) -> None:
    count = 1
    width, height = 2, 8
    entry_size = width * (height - 7) * 2
    offsets_offset = 88 + 5120
    sizes_offset = offsets_offset + count * 4
    headers_offset = sizes_offset + count * 4
    payload_offset = headers_offset + count * 16
    data = bytearray(payload_offset + entry_size)
    struct.pack_into("<I", data, 12, count)
    struct.pack_into("<I", data, 20, 5)
    struct.pack_into("<I", data, offsets_offset, 0)
    struct.pack_into("<I", data, sizes_offset, entry_size)
    struct.pack_into("<HHHHBBHBBBB", data, headers_offset,
                     width, height, 0, 0, 0, 1, 0, 0, 0, width, 0)
    struct.pack_into("<HH", data, payload_offset, 0xFC00, 0x83E0)
    path.write_bytes(data)


def test_type5_gm1_header_parser() -> None:
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / "tile_chevrons.gm1"
        make_type5_gm1(path)
        report = module.parse_gm1_header(path)
        assert report["data_type"] == 5
        assert report["record_count"] == 1
        assert report["records"][0]["width"] == 2
        assert report["records"][0]["height"] == 8
        assert report["records"][0]["entry_size"] == 4


def test_image_metrics_exact_and_transparent() -> None:
    import numpy as np
    a = np.zeros((2, 2, 4), dtype=np.uint8)
    a[0, 0] = [64, 128, 192, 255]
    b = a.copy()
    result = module.metrics(a, b)
    assert result["exact_rgba"]
    assert result["rgba_mae"] == 0
    assert result["alpha_iou"] == 1.0


test_type5_gm1_header_parser()
test_image_metrics_exact_and_transparent()
print("PASS: GM1 type-5 header bounds and RGBA comparison metrics")
