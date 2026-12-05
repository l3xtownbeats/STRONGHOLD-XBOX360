#!/usr/bin/env python3
"""Audit UC_BLD_*/UC_MAP_* string-pointer records in a PE32 executable.

No game binary is written or modified. The report is deterministic JSON.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

TOKEN = re.compile(rb"UC_(?:BLD|MAP)_[A-Z0-9_]+\x00")
RECORD_SIZE = 0x1F0
POINTER_OFFSET = 0x1EC


def u16(data: bytes, offset: int) -> int:
    return struct.unpack_from("<H", data, offset)[0]


def u32(data: bytes, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def parse_sections(data: bytes):
    if data[:2] != b"MZ":
        raise ValueError("not an MZ/PE image")
    pe = u32(data, 0x3C)
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("missing PE signature")
    count = u16(data, pe + 6)
    optional_size = u16(data, pe + 20)
    optional = pe + 24
    if u16(data, optional) != 0x10B:
        raise ValueError("expected PE32 optional header (0x10B)")
    image_base = u32(data, optional + 28)
    table = optional + optional_size
    sections = []
    for index in range(count):
        off = table + index * 40
        name = data[off:off + 8].split(b"\0", 1)[0].decode("ascii", "replace")
        virtual_size, virtual_address, raw_size, raw_offset = struct.unpack_from("<IIII", data, off + 8)
        if raw_offset + raw_size > len(data):
            raise ValueError(f"section {name} extends beyond file")
        sections.append({
            "name": name, "virtual_size": virtual_size,
            "virtual_address": virtual_address, "raw_size": raw_size,
            "raw_offset": raw_offset,
        })
    return image_base, sections


def containing_section(sections, file_offset):
    for section in sections:
        start = section["raw_offset"]
        if start <= file_offset < start + section["raw_size"]:
            return section
    return None


def occurrences(data: bytes, needle: bytes, start: int, end: int):
    pos = start
    while True:
        pos = data.find(needle, pos, end)
        if pos < 0:
            return
        yield pos
        pos += 1


def audit(path: Path):
    data = path.read_bytes()
    image_base, sections = parse_sections(data)
    by_name = {s["name"]: s for s in sections}
    if ".data" not in by_name:
        raise ValueError("PE image has no .data section")
    data_section = by_name[".data"]
    data_start = data_section["raw_offset"]
    data_end = data_start + data_section["raw_size"]

    tokens = {}
    for match in TOKEN.finditer(data):
        name = match.group()[:-1].decode("ascii")
        if name in tokens:
            raise ValueError(f"duplicate token string: {name}")
        tokens[name] = match.start()

    records = []
    for name, string_offset in sorted(tokens.items()):
        section = containing_section(sections, string_offset)
        if section is None:
            raise ValueError(f"{name}: string is not in a PE section")
        string_va = image_base + section["virtual_address"] + string_offset - section["raw_offset"]
        ptr = struct.pack("<I", string_va)
        hits = list(occurrences(data, ptr, data_start, data_end))
        if len(hits) != 1:
            raise ValueError(f"{name}: expected one .data pointer, found {len(hits)}")
        pointer_offset = hits[0]
        record_start = pointer_offset - POINTER_OFFSET
        if record_start < data_start:
            raise ValueError(f"{name}: record begins before .data")
        if pointer_offset + 4 > data_end:
            raise ValueError(f"{name}: pointer field extends beyond .data")
        point_words = struct.unpack_from("<112I", data, record_start)
        point_pairs = list(zip(point_words[::2], point_words[1::2]))
        sentinel_count = sum(pair == (0xFFFFFFFF, 0xFFFFFFFF) for pair in point_pairs)
        default_count = sum(pair == (1, 1) for pair in point_pairs)
        other_pairs = [pair for pair in point_pairs if pair not in ((0xFFFFFFFF, 0xFFFFFFFF), (1, 1))]
        flag_words = [u32(data, record_start + 0x1C0 + index * 4) for index in range(8)]
        records.append({
            "name": name,
            "family": "BLD" if name.startswith("UC_BLD_") else "MAP",
            "string_file_offset": string_offset,
            "string_va": f"0x{string_va:08X}",
            "record_file_offset": record_start,
            "pointer_file_offset": pointer_offset,
            "point_pair_count": len(point_pairs),
            "point_pair_sentinel_count": sentinel_count,
            "point_pair_default_1_1_count": default_count,
            "point_pair_other_count": len(other_pairs),
            "point_pair_other_bounds": {
                "x_min": min((pair[0] for pair in other_pairs), default=None),
                "x_max": max((pair[0] for pair in other_pairs), default=None),
                "y_min": min((pair[1] for pair in other_pairs), default=None),
                "y_max": max((pair[1] for pair in other_pairs), default=None),
            },
            "flag_words_0x1C0_to_0x1DF": flag_words,
            "anchor_xy_0x1E0": [u32(data, record_start + 0x1E0), u32(data, record_start + 0x1E4)],
            "candidate_editor_command_id": u32(data, record_start + 0x1E8),
            "record_tail_dwords": [
                f"0x{u32(data, record_start + off):08X}"
                for off in (0x1E0, 0x1E4, 0x1E8, 0x1EC)
            ],
        })

    records.sort(key=lambda item: item["pointer_file_offset"])
    groups = []
    for record in records:
        if not groups or record["pointer_file_offset"] - groups[-1][-1]["pointer_file_offset"] != RECORD_SIZE:
            groups.append([record])
        else:
            groups[-1].append(record)

    id_owners = {}
    for record in records:
        id_owners.setdefault(record["candidate_editor_command_id"], []).append(record["name"])

    def ranges(values):
        result = []
        for value in sorted(values):
            if not result or value > result[-1][-1] + 1:
                result.append([value])
            else:
                result[-1].append(value)
        return [{"first": group[0], "last": group[-1], "count": len(group)} for group in result]

    families = {}
    for family in ("BLD", "MAP"):
        members = [record for record in records if record["family"] == family]
        families[family] = {
            "count": len(members),
            "unique_candidate_ids": len({record["candidate_editor_command_id"] for record in members}),
            "candidate_id_ranges": ranges(record["candidate_editor_command_id"] for record in members),
        }

    total_pairs = sum(record["point_pair_count"] for record in records)
    sentinel_pairs = sum(record["point_pair_sentinel_count"] for record in records)
    default_pairs = sum(record["point_pair_default_1_1_count"] for record in records)
    other_pairs_count = sum(record["point_pair_other_count"] for record in records)
    other_bounds = [
        pair for record in records
        for pair in (record["point_pair_other_bounds"],)
        if pair["x_min"] is not None
    ]
    flag_histogram = {}
    for record in records:
        for value in record["flag_words_0x1C0_to_0x1DF"]:
            key = str(value)
            flag_histogram[key] = flag_histogram.get(key, 0) + 1

    return {
        "input": path.name,
        "bytes": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "format": "PE32",
        "image_base": f"0x{image_base:08X}",
        "record_size": RECORD_SIZE,
        "record_layout": [
            {"field": "point_pairs", "offset": "0x000", "bytes": 0x1C0, "element_count": 56, "element_type": "u32 x/u32 y"},
            {"field": "flag_words", "offset": "0x1C0", "bytes": 0x20, "element_count": 8, "element_type": "u32"},
            {"field": "anchor_xy", "offset": "0x1E0", "bytes": 8, "element_count": 2, "element_type": "u32"},
            {"field": "candidate_editor_command_id", "offset": "0x1E8", "bytes": 4, "element_count": 1, "element_type": "u32"},
            {"field": "name_pointer", "offset": "0x1EC", "bytes": 4, "element_count": 1, "element_type": "PE32 VA"},
        ],
        "point_pair_summary": {
            "total": total_pairs,
            "sentinel_ffffffff": sentinel_pairs,
            "default_1_1": default_pairs,
            "other": other_pairs_count,
            "other_bounds": {
                "x_min": min((item["x_min"] for item in other_bounds), default=None),
                "x_max": max((item["x_max"] for item in other_bounds), default=None),
                "y_min": min((item["y_min"] for item in other_bounds), default=None),
                "y_max": max((item["y_max"] for item in other_bounds), default=None),
            },
        },
        "flag_word_value_histogram": dict(sorted(flag_histogram.items(), key=lambda item: int(item[0]))),
        "pointer_field_offset": POINTER_OFFSET,
        "token_count": len(tokens),
        "pointer_record_count": len(records),
        "candidate_editor_command_id_summary": {
            "count": len(records),
            "unique_count": len(id_owners),
            "duplicate_ids": {
                str(identifier): names for identifier, names in sorted(id_owners.items()) if len(names) > 1
            },
            "families": families,
            "interpretation": "candidate editor/UI command ordinal; code consumer not yet proven",
        },
        "groups": [{
            "count": len(group),
            "first_pointer_file_offset": f"0x{group[0]['pointer_file_offset']:08X}",
            "last_pointer_file_offset": f"0x{group[-1]['pointer_file_offset']:08X}",
            "names": [record["name"] for record in group],
        } for group in groups],
        "records": records,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    result = audit(args.executable)
    rendered = json.dumps(result, indent=2) + "\n"
    if args.output:
        args.output.write_text(rendered, encoding="utf-8")
    else:
        print(rendered, end="")


if __name__ == "__main__":
    main()
