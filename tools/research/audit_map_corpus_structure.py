#!/usr/bin/env python3
"""Preflight Stronghold MAP container/directory structure without decoding payloads.

This intentionally validates only file/container framing and section-directory
integrity. It does not decompress section data, verify section CRCs, or assign
semantic meaning to section IDs.
"""
from __future__ import annotations

import argparse
import collections
import json
import struct
import sys
from pathlib import Path
from typing import Any

MAP_MAGIC = 0xFFFFFFFF
MAX_FILE_BYTES = 8 * 1024 * 1024
MAX_DESCRIPTION_BYTES = 8 * 1024 * 1024
DIRECTORY_LAYOUTS = {2036: 100, 3036: 150}
SECTION_IDS_OF_INTEREST = (1001, 1005, 1036, 1037, 1045)


class MapFormatError(ValueError):
    """A MAP file failed a structural invariant."""


def _u32(data: bytes, offset: int) -> int:
    if offset < 0 or offset > len(data) - 4:
        raise MapFormatError("u32_out_of_bounds")
    return struct.unpack_from("<I", data, offset)[0]


def _fits(total: int, offset: int, length: int) -> bool:
    return offset >= 0 and length >= 0 and offset <= total and length <= total - offset


def _skip_sized_block(data: bytes, cursor: int, minimum_payload: int, label: str) -> tuple[int, int]:
    length = _u32(data, cursor)
    cursor += 4
    if length < minimum_payload:
        raise MapFormatError(f"{label}_too_short:{length}")
    if not _fits(len(data), cursor, length):
        raise MapFormatError(f"{label}_out_of_bounds:{length}")
    return cursor + length, length


def _parse_directory(data: bytes, offset: int) -> dict[str, Any]:
    if not _fits(len(data), offset, 12):
        raise MapFormatError("directory_header_out_of_bounds")
    directory_size, data_size, section_count = struct.unpack_from("<III", data, offset)
    slots = DIRECTORY_LAYOUTS.get(directory_size)
    if slots is None:
        raise MapFormatError(f"unsupported_directory_size:{directory_size}")
    if section_count == 0 or section_count > slots:
        raise MapFormatError(f"invalid_section_count:{section_count}")
    expected_size = 36 + slots * 20
    if directory_size != expected_size:
        raise MapFormatError("directory_layout_size_mismatch")
    if not _fits(len(data), offset, directory_size):
        raise MapFormatError("directory_out_of_bounds")
    data_offset = offset + directory_size
    if not _fits(len(data), data_offset, data_size):
        raise MapFormatError("section_data_region_out_of_bounds")

    metadata = [_u32(data, offset + 12 + i * 4) for i in range(5)]
    arrays = offset + 32
    array_offsets = [arrays + i * slots * 4 for i in range(5)]
    trailing_metadata = _u32(data, arrays + slots * 20)

    sections: list[dict[str, int]] = []
    seen_ids: set[int] = set()
    ranges: list[tuple[int, int, int]] = []
    for index in range(section_count):
        values = [_u32(data, base + index * 4) for base in array_offsets]
        uncompressed_size, stored_size, section_id, compression, section_offset = values
        if section_id == 0 or uncompressed_size == 0 or stored_size == 0:
            raise MapFormatError(f"section_{index}_zero_field")
        if compression not in (0, 1):
            raise MapFormatError(f"section_{index}_unsupported_compression:{compression}")
        if compression == 0 and uncompressed_size != stored_size:
            raise MapFormatError(f"section_{index}_raw_size_mismatch")
        if section_id in seen_ids:
            raise MapFormatError(f"duplicate_section_id:{section_id}")
        if section_offset > data_size or stored_size > data_size - section_offset:
            raise MapFormatError(f"section_{index}_payload_out_of_bounds")
        end = section_offset + stored_size
        for previous_start, previous_end, previous_id in ranges:
            if section_offset < previous_end and previous_start < end:
                raise MapFormatError(f"section_payload_overlap:{previous_id}:{section_id}")
        seen_ids.add(section_id)
        ranges.append((section_offset, end, section_id))
        sections.append({
            "id": section_id,
            "uncompressed_size": uncompressed_size,
            "stored_size": stored_size,
            "compression": compression,
            "offset": section_offset,
        })

    return {
        "directory_offset": offset,
        "directory_size": directory_size,
        "data_size": data_size,
        "section_count": section_count,
        "directory_slots": slots,
        "metadata": metadata,
        "trailing_metadata": trailing_metadata,
        "sections": sections,
    }


def parse_map_bytes(data: bytes, name: str = "<memory>") -> dict[str, Any]:
    """Validate MAP framing and section-directory metadata only."""
    if len(data) < 20:
        raise MapFormatError("file_header_too_short")
    if len(data) > MAX_FILE_BYTES:
        raise MapFormatError(f"file_too_large:{len(data)}")
    if _u32(data, 0) != MAP_MAGIC:
        raise MapFormatError("invalid_map_magic")

    preview_size, preview_uncompressed, preview_compressed, preview_crc = struct.unpack_from("<IIII", data, 4)
    if preview_size < 12 or preview_compressed == 0:
        raise MapFormatError("invalid_preview_header")
    if preview_size - 12 != preview_compressed or not _fits(len(data), 8, preview_size):
        raise MapFormatError("preview_region_invalid")
    cursor = 8 + preview_size

    if not _fits(len(data), cursor, 24):
        raise MapFormatError("description_header_out_of_bounds")
    description_size = _u32(data, cursor)
    description_uncompressed = _u32(data, cursor + 12)
    description_compressed = _u32(data, cursor + 16)
    description_crc = _u32(data, cursor + 20)
    if description_compressed == 0 or description_size != 20 + description_compressed:
        raise MapFormatError("invalid_description_size")
    if description_uncompressed == 0 or description_uncompressed > MAX_DESCRIPTION_BYTES:
        raise MapFormatError("description_uncompressed_size_invalid")
    description_total = 24 + description_compressed
    if not _fits(len(data), cursor, description_total):
        raise MapFormatError("description_region_out_of_bounds")
    cursor += description_total

    u_blocks: list[int] = []
    for index, minimum in enumerate((8, 28, 12), start=1):
        cursor, block_size = _skip_sized_block(data, cursor, minimum, f"u{index}")
        u_blocks.append(block_size)

    u4_marker = _u32(data, cursor)
    if u4_marker == 0:
        u_blocks.append(0)
        cursor += 4
        reserved_or_directory = _u32(data, cursor)
        if reserved_or_directory in DIRECTORY_LAYOUTS:
            reserved = None
            directory_offset = cursor
        else:
            reserved = reserved_or_directory
            cursor += 4
            directory_offset = cursor
    elif u4_marker in (4, 8, 12):
        cursor, block_size = _skip_sized_block(data, cursor, u4_marker, "u4")
        u_blocks.append(block_size)
        reserved_or_directory = _u32(data, cursor)
        if reserved_or_directory in DIRECTORY_LAYOUTS:
            reserved = None
            directory_offset = cursor
        else:
            reserved = reserved_or_directory
            cursor += 4
            directory_offset = cursor
    else:
        raise MapFormatError(f"unsupported_u4_marker:{u4_marker}")

    directory = _parse_directory(data, directory_offset)
    directory.update({
        "file_bytes": len(data),
        "preview_uncompressed_bytes": preview_uncompressed,
        "preview_compressed_bytes": preview_compressed,
        "preview_crc32_header": preview_crc,
        "description_uncompressed_bytes": description_uncompressed,
        "description_compressed_bytes": description_compressed,
        "description_crc32_header": description_crc,
        "u_block_sizes": u_blocks,
        "reserved_metadata": reserved,
        "name": name,
        "section_ids": [section["id"] for section in directory["sections"]],
    })
    return directory


def audit_directory(root: Path) -> dict[str, Any]:
    files = sorted(path for path in root.rglob("*") if path.is_file() and path.suffix.lower() == ".map")
    if not files:
        raise MapFormatError(f"no .map files found under {root}")

    results: list[dict[str, Any]] = []
    failures: list[dict[str, Any]] = []
    section_presence: collections.Counter[int] = collections.Counter()
    section_shapes: dict[int, collections.Counter[tuple[int, int]]] = collections.defaultdict(collections.Counter)
    for path in files:
        relative = path.relative_to(root).as_posix()
        try:
            parsed = parse_map_bytes(path.read_bytes(), relative)
            results.append(parsed)
            for section in parsed["sections"]:
                section_presence[section["id"]] += 1
                section_shapes[section["id"]][(section["uncompressed_size"], section["compression"])] += 1
        except (OSError, MapFormatError, struct.error) as exc:
            failures.append({"name": relative, "reason": str(exc)})

    return {
        "scope": "structural_preflight_only_no_decompression_or_crc_validation",
        "root": str(root),
        "total_maps": len(files),
        "structural_pass": len(results),
        "structural_fail": len(failures),
        "section_count_histogram": {
            str(key): value for key, value in sorted(collections.Counter(x["section_count"] for x in results).items())
        },
        "section_presence": {str(key): value for key, value in sorted(section_presence.items())},
        "sections_of_interest": {
            str(section_id): {
                "present_in_maps": section_presence[section_id],
                "uncompressed_size_and_compression": {
                    f"{size}:{compression}": count
                    for (size, compression), count in sorted(section_shapes[section_id].items())
                },
            }
            for section_id in SECTION_IDS_OF_INTEREST
        },
        "mission_filename_count": sum(
            1 for result in results if Path(result["name"]).name.lower().startswith("mission")
        ),
        "failures": failures,
        "maps": results,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("map_root", type=Path, help="directory containing extracted .map files")
    parser.add_argument("--json-out", type=Path, help="write the full machine-readable report")
    parser.add_argument("--summary-only", action="store_true", help="print summary without per-map rows")
    args = parser.parse_args(argv)

    try:
        report = audit_directory(args.map_root)
    except (OSError, MapFormatError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    if args.json_out is not None:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    output = dict(report)
    if args.summary_only:
        output.pop("maps", None)
    print(json.dumps(output, ensure_ascii=False, indent=2))
    return 1 if report["structural_fail"] else 0


if __name__ == "__main__":
    raise SystemExit(main())
