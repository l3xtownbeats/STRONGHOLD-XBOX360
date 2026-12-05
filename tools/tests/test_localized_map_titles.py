#!/usr/bin/env python3
"""Synthetic tests for the standalone mission title ↔ MAP filename audit."""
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


def make_tex_section_219(strings: list[str]) -> bytes:
    payload = b"".join(s.encode("utf-16le") + b"\0\0\0\0" for s in strings)
    payload += b"\0" * 9
    units = len(payload) // 2
    # Sections 0..218 are empty; section 219 contains the title list.
    offsets = [0] * 220 + [units] * 30
    assert len(offsets) == 250
    return struct.pack("<" + "I" * 250, *offsets) + payload


def make_map(map_side: int = 200) -> bytes:
    preview_payload = b"P"
    preview = struct.pack("<III", 1, 1, 0x12345678) + preview_payload
    description_payload = b"D"
    description = struct.pack("<IIIIII", 21, 0, 0, 1, 1, 0x87654321) + description_payload
    blocks = b""
    for size in (8, 28, 12):
        blocks += struct.pack("<I", size) + bytes([size & 0xFF]) * size
    blocks += struct.pack("<I", 0)
    slots = 100
    directory_size = 2036
    section_payload = struct.pack("<I", map_side)
    directory = bytearray(struct.pack("<III", directory_size, 4, 1))
    directory += struct.pack("<IIIII", 155, 0, 0, 0, 0)
    arrays = bytearray(slots * 20)
    struct.pack_into("<I", arrays, 0, 4)
    struct.pack_into("<I", arrays, slots * 4, 4)
    struct.pack_into("<I", arrays, 2 * slots * 4, 1050)
    struct.pack_into("<I", arrays, 3 * slots * 4, 0)
    struct.pack_into("<I", arrays, 4 * slots * 4, 0)
    directory += arrays + struct.pack("<I", 0)
    assert len(directory) == directory_size
    return struct.pack("<I", 0xFFFFFFFF) + struct.pack("<I", len(preview)) + preview + \
        description + blocks + bytes(directory) + section_payload


def test_all_titles_bind_exact_or_punctuation_only() -> None:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        maps = root / "maps"
        maps.mkdir()
        tex = root / "sh.tex"
        tex.write_bytes(make_tex_section_219([
            audit.TITLE_SECTION_CAPTION,
            "Благословение крестьян",
            "Нужны союзники?",
            "Вам не страшен серый волк?",
        ]))
        (maps / "Благословение крестьян.map").write_bytes(make_map(300))
        (maps / "Нужны союзники.map").write_bytes(make_map(200))
        (maps / "Вам не страшен серый волк.map").write_bytes(make_map(400))
        (maps / "Blessing the Peasants.map").write_bytes((maps / "Благословение крестьян.map").read_bytes())
        (maps / "Need an Ally.map").write_bytes((maps / "Нужны союзники.map").read_bytes())
        (maps / "Who's afraid of the big bad wolf.map").write_bytes((maps / "Вам не страшен серый волк.map").read_bytes())
        report = audit.build_report(tex, maps)
        result = report["result"]
        assert result["map_files_scanned"] == 3
        assert result["map_files_structurally_parsed"] == 3
        assert result["standalone_title_count"] == 3
        assert result["exact_filename_matches"] == 1
        assert result["punctuation_only_matches"] == 2
        assert result["unmatched_titles"] == 0
        assert result["english_ascii_counterparts_byte_identical"] == 3
        assert report["standalone_missions"][0]["map_side"] == 300


def test_missing_title_and_invalid_map_are_not_hidden() -> None:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        maps = root / "maps"
        maps.mkdir()
        tex = root / "sh.tex"
        tex.write_bytes(make_tex_section_219([
            audit.TITLE_SECTION_CAPTION,
            "Неизвестная миссия",
        ]))
        (maps / "broken.map").write_bytes(b"not a map")
        report = audit.build_report(tex, maps)
        result = report["result"]
        assert result["structural_failures"] == 1
        assert result["unmatched_titles"] == 1
        assert report["standalone_missions"][0]["map_file"] is None


def main() -> int:
    test_all_titles_bind_exact_or_punctuation_only()
    test_missing_title_and_invalid_map_are_not_hidden()
    print("PASS: standalone mission title ↔ MAP audit regressions")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
