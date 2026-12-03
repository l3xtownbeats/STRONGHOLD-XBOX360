#!/usr/bin/env python3
"""End-to-end host test for the paired Stronghold MAP section diff CLI."""

from __future__ import annotations

import csv
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


TILE_COUNT = 80_400
DIRECTORY_SIZE = 2_036


def pack_u32_array(values: list[int]) -> bytes:
    assert len(values) == 100
    return struct.pack("<100I", *values)


def make_map(path: Path, edited: bool) -> None:
    layer_1001 = bytearray(TILE_COUNT * 2)
    layer_1036 = bytearray(TILE_COUNT * 2)
    layer_1037 = bytearray(TILE_COUNT)

    if edited:
        struct.pack_into("<H", layer_1036, 17 * 2, 0x0102)
        struct.pack_into("<H", layer_1001, 19 * 2, 512)
        layer_1037[19] = 4

    sections = [
        (1001, bytes(layer_1001)),
        (1036, bytes(layer_1036)),
        (1037, bytes(layer_1037)),
    ]
    data_size = sum(len(payload) for _, payload in sections)

    # MAP preview header + one byte placeholder payload. The C parser validates
    # container structure here; preview decompression is outside this test.
    output = bytearray(struct.pack("<II", 0xFFFFFFFF, 13))
    output += struct.pack("<III", 1, 1, 0)
    output += b"P"

    # Description block: 24-byte header plus one byte placeholder payload.
    output += struct.pack("<IIIIII", 21, 0, 0, 1, 1, 0)
    output += b"D"

    # U1/U2/U3 blocks have their minimum accepted payload sizes.
    for size in (8, 28, 12):
        output += struct.pack("<I", size)
        output += bytes(size)

    # Retail MAP variant with an empty U4 block and no reserved DWORD.
    output += struct.pack("<I", 0)

    assert len(output) >= 8
    offsets: list[int] = []
    cursor = 0
    for _, payload in sections:
        offsets.append(cursor)
        cursor += len(payload)
    assert cursor == data_size

    output += struct.pack("<III", DIRECTORY_SIZE, data_size, len(sections))
    output += struct.pack("<5I", 0, 0, 0, 0, 0)

    sizes = [len(payload) for _, payload in sections] + [0] * 97
    ids = [section_id for section_id, _ in sections] + [0] * 97
    compressions = [0] * 100
    stored_sizes = sizes[:]
    section_offsets = offsets + [0] * 97

    output += pack_u32_array(sizes)
    output += pack_u32_array(stored_sizes)
    output += pack_u32_array(ids)
    output += pack_u32_array(compressions)
    output += pack_u32_array(section_offsets)
    output += struct.pack("<I", 0)

    directory_length = 12 + 20 + 5 * 100 * 4 + 4
    assert directory_length == DIRECTORY_SIZE
    for _, payload in sections:
        output += payload

    path.write_bytes(output)


def main() -> int:
    if len(sys.argv) != 2:
        print(f"Usage: {sys.argv[0]} PATH_TO_DIFF_STRONGHOLD_MAPS", file=sys.stderr)
        return 2

    executable = Path(sys.argv[1]).resolve()
    if not executable.is_file():
        print(f"FAIL: diff CLI not found: {executable}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stronghold-map-pair-diff-") as temp:
        root = Path(temp)
        baseline = root / "baseline.map"
        candidate = root / "candidate.map"
        prefix = root / "pair"
        make_map(baseline, edited=False)
        make_map(candidate, edited=True)

        completed = subprocess.run(
            [str(executable), str(baseline), str(candidate), str(prefix)],
            check=False,
            capture_output=True,
            text=True,
        )
        if completed.returncode != 0:
            print(completed.stdout, end="")
            print(completed.stderr, end="", file=sys.stderr)
            print(f"FAIL: diff CLI exited {completed.returncode}", file=sys.stderr)
            return 1

        expected_summary = (
            "PAIR_DIFF_SUMMARY_V1,comparable_sections=3,changed_tiles=2,"
            "focus_1036_1037_tiles=2"
        )
        if expected_summary not in completed.stdout:
            print(completed.stdout, end="")
            print("FAIL: unexpected diff summary", file=sys.stderr)
            return 1

        with (root / "pair.sections.csv").open(newline="", encoding="utf-8") as handle:
            sections = {row["section_id"]: row for row in csv.DictReader(handle)}
        for section_id, changed_tiles, changed_bytes in (
            ("1001", "1", "1"),
            ("1036", "1", "2"),
            ("1037", "1", "1"),
        ):
            row = sections[section_id]
            assert row["status"] == "COMPARED", row
            assert row["changed_tiles"] == changed_tiles, row
            assert row["changed_bytes"] == changed_bytes, row

        with (root / "pair.changed.csv").open(newline="", encoding="utf-8") as handle:
            changed = {int(row["serialized_index"]): row for row in csv.DictReader(handle)}
        assert set(changed) == {17, 19}, changed
        assert changed[17]["serialized_row"] == "3"
        assert changed[17]["serialized_column"] == "5"
        assert changed[17]["screen_x"] == "2"
        assert changed[17]["screen_y"] == "5"
        assert changed[17]["changed_sections"] == "1036"
        assert changed[17]["section_1036_baseline"] == "0"
        assert changed[17]["section_1036_candidate"] == str(0x0102)
        assert changed[19]["changed_sections"] == "1001;1037"
        assert changed[19]["section_1001_candidate"] == "512"
        assert changed[19]["section_1037_candidate"] == "4"

        with (root / "pair.focus.csv").open(newline="", encoding="utf-8") as handle:
            focus = {int(row["serialized_index"]): row for row in csv.DictReader(handle)}
        assert set(focus) == {17, 19}, focus
        assert all(row["focus_1036_1037"] == "1" for row in focus.values())

    print("PASS: paired MAP parser, section CRC/layout path, per-tile CSV, and 1036/1037 focus report")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
