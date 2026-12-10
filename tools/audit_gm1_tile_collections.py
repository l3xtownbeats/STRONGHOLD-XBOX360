#!/usr/bin/env python3
"""Audit Stronghold GM1 type-3 tile-object collections without extracting pixels.

The output records file identity, image headers and verified square part groups.
It does not infer a game's runtime building ID or placement footprint.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import struct
from pathlib import Path


HEADER_BYTES = 88
PALETTE_BYTES = 5120
IMAGE_HEADER_BYTES = 16
MAX_IMAGES = 4096
MAX_PARTS = 225


def read_u32(data: bytes, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def parse_gm1(path: Path) -> dict:
    data = path.read_bytes()
    if len(data) < HEADER_BYTES + PALETTE_BYTES:
        raise ValueError(f"{path}: truncated GM1 header/palette")

    image_count = read_u32(data, 12)
    data_type = read_u32(data, 20)
    if not 0 < image_count <= MAX_IMAGES:
        raise ValueError(f"{path}: implausible image count {image_count}")
    if data_type != 3:
        raise ValueError(f"{path}: expected GM1 type 3 tile objects, found {data_type}")

    offsets_at = HEADER_BYTES + PALETTE_BYTES
    sizes_at = offsets_at + image_count * 4
    headers_at = sizes_at + image_count * 4
    data_at = headers_at + image_count * IMAGE_HEADER_BYTES
    if data_at > len(data):
        raise ValueError(f"{path}: truncated GM1 offset/size/header tables")

    images = []
    for index in range(image_count):
        offset = read_u32(data, offsets_at + index * 4)
        size = read_u32(data, sizes_at + index * 4)
        header = headers_at + index * IMAGE_HEADER_BYTES
        width, height, x, y = struct.unpack_from("<HHHH", data, header)
        part, parts = struct.unpack_from("<BB", data, header + 8)
        tile_offset = struct.unpack_from("<H", data, header + 10)[0]
        direction, horizontal_offset, part_width, color = struct.unpack_from(
            "<BBBB", data, header + 12
        )
        if offset > len(data) - data_at or size > len(data) - data_at - offset:
            raise ValueError(f"{path}: image {index} data range exceeds payload")
        images.append({
            "index": index,
            "offset": offset,
            "size": size,
            "width": width,
            "height": height,
            "offset_x": x,
            "offset_y": y,
            "part": part,
            "parts": parts,
            "tile_offset_y": tile_offset,
            "direction": direction,
            "horizontal_offset": horizontal_offset,
            "part_width": part_width,
            "color": color,
        })

    starts = [image["index"] for image in images if image["part"] == 0]
    if not starts or starts[0] != 0:
        raise ValueError(f"{path}: image zero is not the start of a type-3 collection")

    groups = []
    for group_number, start in enumerate(starts):
        end = starts[group_number + 1] if group_number + 1 < len(starts) else image_count
        members = images[start:end]
        declared_parts = members[0]["parts"]
        if not 1 <= declared_parts <= MAX_PARTS:
            raise ValueError(
                f"{path}: group at image {start} has invalid part count {declared_parts}"
            )
        side = math.isqrt(declared_parts)
        if side * side != declared_parts:
            raise ValueError(
                f"{path}: group at image {start} declares non-square part count {declared_parts}"
            )
        if len(members) != declared_parts:
            raise ValueError(
                f"{path}: group at image {start} has {len(members)} entries, expected {declared_parts}"
            )
        for part_index, member in enumerate(members):
            if member["part"] != part_index or member["parts"] != declared_parts:
                raise ValueError(
                    f"{path}: broken part sequence at image {member['index']} "
                    f"(part={member['part']}, parts={member['parts']})"
                )
        groups.append({
            "first_image": start,
            "last_image_exclusive": end,
            "part_count": declared_parts,
            "diamond_grid_side": side,
            "tile_offset_y_min": min(image["tile_offset_y"] for image in members),
            "tile_offset_y_max": max(image["tile_offset_y"] for image in members),
            "image_height_min": min(image["height"] for image in members),
            "image_height_max": max(image["height"] for image in members),
            "directions": sorted({image["direction"] for image in members}),
        })

    histogram = {}
    for group in groups:
        key = str(group["part_count"])
        histogram[key] = histogram.get(key, 0) + 1

    return {
        "file": path.name,
        "bytes": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "format": "GM1",
        "data_type": data_type,
        "image_count": image_count,
        "collection_count": len(groups),
        "part_count_histogram": dict(sorted(histogram.items(), key=lambda item: int(item[0]))),
        "groups": groups,
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="+", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    result = {"schema": 1, "files": [parse_gm1(path) for path in args.files]}
    rendered = json.dumps(result, indent=2) + "\n"
    if args.output:
        args.output.write_text(rendered, encoding="utf-8")
    else:
        print(rendered, end="")


if __name__ == "__main__":
    main()
