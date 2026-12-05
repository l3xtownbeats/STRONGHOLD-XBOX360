#!/usr/bin/env python3
"""Synthetic tests for exact sh.tex ↔ MAP filename title matching."""
from __future__ import annotations

import importlib.util
import struct
import sys
import tempfile
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "audit_localized_map_titles.py"
spec = importlib.util.spec_from_file_location("localized_map_titles", SCRIPT)
assert spec and spec.loader
audit = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = audit
spec.loader.exec_module(audit)


def make_tex(strings: list[str]) -> bytes:
    # Production reader uses a 250-entry offset table (249 sections).
    payload = b"".join(s.encode("utf-16le") + b"\0\0\0\0" for s in strings)
    payload += b"\0" * 9
    units = len(payload) // 2
    offsets = [0, units] + [units] * 248
    return struct.pack("<" + "I" * 250, *offsets) + payload


def make_map(map_side: int = 200) -> bytes:
    preview_payload = b"P"
    preview = struct.pack("<III", 1, 1, 0x12345678) + preview_payload
    description_payload = b"D"
    description = struct.pack("<IIIIII", 21, 0, 0, 1, 1, 0x87654321) + description_payload
    blocks = b""
    for size in (8, 28, 12):
        blocks += struct.pack("<I", size) + bytes([size & 0xFF]) * size
    # Empty U4 block followed by a directory with one section.
    blocks += struct.pack("<I", 0)
    slots = 100
    directory_size = 2036
    section_payload = struct.pack("<I", map_side)
    directory = bytearray(struct.pack("<III", directory_size, 4, 1))
    directory += struct.pack("<IIIII", 155, 0, 0, 0, 0)
    arrays = bytearray(slots * 20)
    struct.pack_into("<I", arrays, 2 * slots * 4, 1050)
    struct.pack_into("<I", arrays, 0, 4)
    struct.pack_into("<I", arrays, slots * 4, 4)
    struct.pack_into("<I", arrays, 3 * slots * 4, 0)
    struct.pack_into("<I", arrays, 4 * slots * 4, 0)
    directory += arrays + struct.pack("<I", 0)
    assert len(directory) == directory_size
    return struct.pack("<I", 0xFFFFFFFF) + preview + description + blocks + bytes(directory) + section_payload


def test_exact_title_match_and_map_side() -> None:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        maps = root / "maps"
        maps.mkdir()
        tex = root / "sh.tex"
        tex.write_bytes(make_tex(["Благословение крестьян", "Другой текст"]))
        (maps / "Благословение крестьян.map").write_bytes(make_map(300))
        (maps / "unmatched.map").write_bytes(make_map(160))
        report = audit.build_report(tex, maps)
        assert report["result"]["map_files_scanned"] == 2
        assert report["result"]["map_files_structurally_parsed"] == 2
        assert report["result"]["exact_title_matches"] == 1
        assert report["matches"][0]["title"] == "Благословение крестьян"
        assert report["matches"][0]["map_side"] == 300
        assert report["result"]["unmatched_map_files"] == 1


def test_normalization_and_invalid_map_rejection() -> None:
    assert audit.normalize("  ТИРАН.  ") == audit.normalize("Тиран")
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        tex = root / "sh.tex"
        tex.write_bytes(make_tex(["Тиран"]))
        (root / "Тиран.map").write_bytes(b"not a map")
        report = audit.build_report(tex, root)
        assert report["result"]["structural_failures"] == 1
        assert report["result"]["exact_title_matches"] == 0


def main() -> int:
    test_exact_title_match_and_map_side()
    test_normalization_and_invalid_map_rejection()
    print("PASS: localized MAP title audit regressions")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
