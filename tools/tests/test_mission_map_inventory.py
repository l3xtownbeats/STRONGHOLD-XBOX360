#!/usr/bin/env python3
"""Synthetic regressions for numeric mission MAP inventory."""
from __future__ import annotations

import importlib.util
import struct
import sys
import tempfile
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "audit_mission_map_inventory.py"
spec = importlib.util.spec_from_file_location("mission_map_inventory", SCRIPT)
assert spec and spec.loader
inventory = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = inventory
spec.loader.exec_module(inventory)


def build_map(map_size: int = 200) -> bytes:
    preview = struct.pack("<IIII", 13, 1, 1, 0x12345678) + b"P"
    description = struct.pack("<IIIIII", 21, 0, 0, 1, 1, 0x87654321) + b"D"
    blocks = b""
    for size in (8, 28, 12):
        blocks += struct.pack("<I", size) + bytes([size & 0xFF]) * size
    blocks += struct.pack("<I", 12) + bytes([0x44]) * 12
    blocks += struct.pack("<I", 0xAABBCCDD)
    payload = struct.pack("<I", map_size)
    slots, directory_size = 100, 2036
    header = struct.pack("<III", directory_size, len(payload), 1)
    metadata = struct.pack("<IIIII", 155, 0, 0, 0, 0)
    arrays = bytearray(slots * 20)
    for index, value in enumerate((4, 4, 1050, 0, 0)):
        struct.pack_into("<I", arrays, index * slots * 4, value)
    directory = header + metadata + bytes(arrays) + struct.pack("<I", 0)
    assert len(directory) == directory_size
    return struct.pack("<I", 0xFFFFFFFF) + preview + description + blocks + directory + payload


def test_catalog_and_exact_identity() -> None:
    with tempfile.TemporaryDirectory() as temporary:
        base = Path(temporary)
        original, hd = base / "original", base / "hd"
        original.mkdir()
        hd.mkdir()
        (original / "mission1.map").write_bytes(build_map(160))
        (hd / "mission1.map").write_bytes(build_map(160))
        (original / "mission2.map").write_bytes(build_map(300))
        (hd / "mission3.map").write_bytes(build_map(400))
        report = inventory.build_inventory(original, hd)
        assert report["original_mission_map_count"] == 2
        assert report["hd_mission_map_count"] == 2
        assert report["matched_names"] == 1
        assert report["byte_identical_matches"] == 1
        assert report["missing_from_original"] == [3]
        assert report["missing_from_hd"] == [2]
        assert report["maps"][0]["original"]["map_size"] == 160
        assert report["maps"][0]["hd"]["map_size"] == 160
        assert "not campaign" in inventory.render_markdown(report)


def test_rejects_invalid_map_size() -> None:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        (root / "mission0.map").write_bytes(build_map(250))
        try:
            inventory.scan_source(root)
        except ValueError as exc:
            assert "unsupported section-1050" in str(exc)
        else:
            raise AssertionError("unsupported map size was accepted")


def test_ignores_non_numeric_map_names() -> None:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        (root / "mission.map").write_bytes(build_map())
        (root / "missionX.map").write_bytes(build_map())
        try:
            inventory.scan_source(root)
        except ValueError as exc:
            assert "no numeric mission" in str(exc)
        else:
            raise AssertionError("non-numeric mission names were inventoried")


def main() -> int:
    test_catalog_and_exact_identity()
    test_rejects_invalid_map_size()
    test_ignores_non_numeric_map_names()
    print("PASS: numeric mission MAP inventory regressions")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
