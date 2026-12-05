#!/usr/bin/env python3
"""Find exact localized sh.tex record ↔ MAP filename-stem matches.

The audit is intentionally lexical: it does not infer campaign, mission order,
or game mode from a title match.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import unicodedata
from pathlib import Path
from typing import Any


def normalize(value: str) -> str:
    value = unicodedata.normalize("NFC", value).strip().casefold()
    value = re.sub(r"\s+", " ", value)
    return value.rstrip(" .")


def cp1251_widened_to_text(raw: bytes) -> str:
    value = raw.decode("utf-16le", errors="strict")
    chars = []
    for character in value:
        codepoint = ord(character)
        if codepoint <= 0xFF:
            chars.append(bytes((codepoint,)).decode("cp1251", errors="replace"))
        else:
            chars.append(character)
    return "".join(chars)


def parse_tex_records(data: bytes, section_count: int = 249) -> list[dict[str, Any]]:
    offset_count = section_count + 1
    header_bytes = offset_count * 4
    if len(data) < header_bytes:
        raise ValueError("sh.tex is shorter than its offset table")
    offsets = struct.unpack_from("<" + "I" * offset_count, data, 0)
    max_units = (len(data) - header_bytes) // 2
    if any(value > max_units for value in offsets):
        raise ValueError("sh.tex offset outside resource")
    if any(offsets[i] > offsets[i + 1] for i in range(section_count)):
        raise ValueError("sh.tex offsets are not monotonic")

    records: list[dict[str, Any]] = []
    for section in range(section_count):
        start = header_bytes + offsets[section] * 2
        raw_end = header_bytes + offsets[section + 1] * 2
        section_end = raw_end - 9 if raw_end >= 9 else 0
        cursor = start
        index = 0
        while cursor < section_end:
            terminator = cursor
            found = False
            while terminator <= raw_end and raw_end - terminator >= 2:
                if data[terminator:terminator + 2] == b"\0\0":
                    found = True
                    break
                if raw_end - terminator < 4:
                    break
                terminator += 2
            if not found:
                raise ValueError(f"section {section}, record {index}: missing UTF-16 NUL")
            raw_text = data[cursor:terminator]
            if len(raw_text) & 1:
                raise ValueError(f"section {section}, record {index}: odd UTF-16 byte count")
            text = cp1251_widened_to_text(raw_text)
            after = raw_end - terminator
            if after == 2:
                next_cursor = raw_end
            elif after >= 4:
                next_cursor = terminator + 4
            else:
                raise ValueError(f"section {section}, record {index}: invalid terminator tail")
            if next_cursor <= cursor:
                raise ValueError(f"section {section}, record {index}: parser did not advance")
            records.append({"section": section, "record": index, "text": text})
            cursor = next_cursor
            index += 1
    return records


def parse_map_size(path: Path) -> tuple[int, int]:
    data = path.read_bytes()
    if len(data) < 20 or struct.unpack_from("<I", data, 0)[0] != 0xFFFFFFFF:
        raise ValueError(f"{path}: invalid MAP magic")
    preview_size = struct.unpack_from("<I", data, 4)[0]
    cursor = 8 + preview_size
    if cursor + 24 > len(data):
        raise ValueError(f"{path}: truncated description header")
    description_size = struct.unpack_from("<I", data, cursor)[0]
    description_compressed = struct.unpack_from("<I", data, cursor + 16)[0]
    if description_size != 20 + description_compressed:
        raise ValueError(f"{path}: invalid description block size")
    cursor += 24 + description_compressed

    for block_index, minimum in enumerate((8, 28, 12)):
        if cursor + 4 > len(data):
            raise ValueError(f"{path}: truncated U block {block_index}")
        block_size = struct.unpack_from("<I", data, cursor)[0]
        cursor += 4
        if block_size < minimum or cursor + block_size > len(data):
            raise ValueError(f"{path}: invalid U block {block_index}")
        cursor += block_size

    if cursor + 4 > len(data):
        raise ValueError(f"{path}: truncated U4 block")
    u4_size = struct.unpack_from("<I", data, cursor)[0]
    if u4_size == 0:
        cursor += 4
    elif u4_size in (4, 8, 12):
        cursor += 4
        if cursor + u4_size + 4 > len(data):
            raise ValueError(f"{path}: truncated U4 payload/reserved word")
        cursor += u4_size + 4
    else:
        raise ValueError(f"{path}: unsupported U4 block size {u4_size}")

    directory_size = struct.unpack_from("<I", data, cursor)[0]
    if directory_size not in (2036, 3036):
        cursor += 4
        if cursor + 4 > len(data):
            raise ValueError(f"{path}: missing MAP directory")
        directory_size = struct.unpack_from("<I", data, cursor)[0]
    if directory_size not in (2036, 3036) or cursor + directory_size > len(data):
        raise ValueError(f"{path}: invalid MAP directory size")
    _, data_size, section_count = struct.unpack_from("<III", data, cursor)
    slots = (directory_size - 36) // 20
    if section_count == 0 or section_count > slots:
        raise ValueError(f"{path}: invalid MAP section count")
    data_offset = cursor + directory_size
    if data_offset + data_size > len(data):
        raise ValueError(f"{path}: MAP section data outside file")

    arrays = cursor + 32
    uncompressed = arrays
    stored = uncompressed + slots * 4
    ids = stored + slots * 4
    compression = ids + slots * 4
    offsets = compression + slots * 4
    map_size = None
    for index in range(section_count):
        section_id = struct.unpack_from("<I", data, ids + index * 4)[0]
        if section_id != 1050:
            continue
        unc = struct.unpack_from("<I", data, uncompressed + index * 4)[0]
        stored_size = struct.unpack_from("<I", data, stored + index * 4)[0]
        comp = struct.unpack_from("<I", data, compression + index * 4)[0]
        section_offset = struct.unpack_from("<I", data, offsets + index * 4)[0]
        if unc != 4 or stored_size != 4 or comp != 0:
            raise ValueError(f"{path}: section 1050 is not a raw four-byte value")
        if section_offset + 4 > data_size:
            raise ValueError(f"{path}: section 1050 outside section data")
        map_size = struct.unpack_from("<I", data, data_offset + section_offset)[0]
        break
    if map_size not in (160, 200, 300, 400):
        raise ValueError(f"{path}: unsupported/missing section-1050 map side {map_size}")
    return map_size, section_count


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def build_report(tex_path: Path, maps_root: Path) -> dict[str, Any]:
    tex_data = tex_path.read_bytes()
    strings = parse_tex_records(tex_data)
    index: dict[str, list[dict[str, Any]]] = {}
    for item in strings:
        key = normalize(item["text"])
        if key:
            index.setdefault(key, []).append(item)

    map_files = sorted((p for p in maps_root.rglob("*.map") if p.is_file()),
                       key=lambda p: p.as_posix().casefold())
    if not map_files:
        raise ValueError(f"no MAP files found under {maps_root}")
    matches = []
    failed = []
    for path in map_files:
        try:
            map_side, section_count = parse_map_size(path)
        except (OSError, ValueError, struct.error) as error:
            failed.append({"file": path.name, "error": str(error)})
            continue
        key = normalize(path.stem)
        for text_record in index.get(key, []):
            matches.append({
                "file": path.name,
                "relative_path": path.relative_to(maps_root).as_posix(),
                "title": text_record["text"],
                "tex_section": text_record["section"],
                "tex_record": text_record["record"],
                "map_side": map_side,
                "section_count": section_count,
                "bytes": path.stat().st_size,
                "sha256": sha256_file(path),
            })
    return {
        "schema_version": 1,
        "scope": "Exact normalized equality between Russian sh.tex records and MAP filename stems; no campaign/mode inference.",
        "sources": {
            "sh_tex": {"filename": tex_path.name, "bytes": len(tex_data), "sha256": hashlib.sha256(tex_data).hexdigest()},
            "maps_root": str(maps_root),
            "map_file_count": len(map_files),
        },
        "result": {
            "map_files_scanned": len(map_files),
            "map_files_structurally_parsed": len(map_files) - len(failed),
            "structural_failures": len(failed),
            "exact_title_matches": len(matches),
            "unmatched_map_files": len(map_files) - len({m["relative_path"] for m in matches}),
            "failures": failed,
        },
        "matches": matches,
        "interpretation_limits": [
            "An exact match proves only normalized equality between a non-empty Russian sh.tex record and a MAP filename stem.",
            "It does not identify a campaign, mission order, tutorial, siege, multiplayer or standalone mode.",
            "It does not infer objectives, triggers, stockpiles, units or victory conditions.",
        ],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sh_tex", type=Path)
    parser.add_argument("maps_root", type=Path)
    parser.add_argument("--json-out", type=Path, required=True)
    args = parser.parse_args()
    try:
        report = build_report(args.sh_tex, args.maps_root)
    except (OSError, ValueError, struct.error) as error:
        parser.exit(2, f"ERROR: {error}\n")
    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report["result"], ensure_ascii=False))
    return 0 if report["result"]["structural_failures"] == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
