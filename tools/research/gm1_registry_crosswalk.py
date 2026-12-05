#!/usr/bin/env python3
"""Read-only crosswalk for candidate global GM1 record IDs in MAP section 1002.

This tool does not assign final gameplay semantics. It only maps each 16-bit
section value through the executable-derived, edition-specific GM1 registry.
"""
from __future__ import annotations

import argparse
import bisect
import csv
import json
import struct
from collections import Counter, defaultdict
from pathlib import Path
from typing import Any


def load_registry(path: Path, edition: str) -> tuple[list[dict[str, Any]], int]:
    suffix = edition.lower()
    if suffix not in {"original", "hd"}:
        raise ValueError("edition must be 'original' or 'hd'")

    required = {
        "slot", "resource_name", "kind", "gm1_type",
        f"record_count_{suffix}", f"global_record_base_{suffix}",
        f"global_record_last_{suffix}",
    }
    with path.open("r", encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames is None or not required.issubset(reader.fieldnames):
            raise ValueError(f"registry is missing columns: {sorted(required)}")

        ranges: list[dict[str, Any]] = []
        cursor = 0
        expected_slot = 0
        for row in reader:
            slot = int(row["slot"])
            if slot != expected_slot:
                raise ValueError(f"registry slot sequence breaks at {expected_slot}: got {slot}")
            expected_slot += 1

            name = row["resource_name"]
            kind = row["kind"]
            count = int(row[f"record_count_{suffix}"])
            base = int(row[f"global_record_base_{suffix}"])
            last_text = row[f"global_record_last_{suffix}"].strip()
            if base != cursor:
                raise ValueError(
                    f"global record base discontinuity at slot {slot} ({name}): "
                    f"expected {cursor}, got {base}"
                )

            if kind == "placeholder":
                if count != 0 or last_text:
                    raise ValueError(f"placeholder slot {slot} must have zero records and blank last index")
                continue
            if kind != "asset" or count <= 0 or not last_text:
                raise ValueError(f"invalid registry entry at slot {slot} ({name})")

            last = int(last_text)
            if last != base + count - 1:
                raise ValueError(f"invalid record range at slot {slot} ({name})")
            gm1_type = int(row["gm1_type"])
            ranges.append({
                "slot": slot,
                "name": name,
                "gm1_type": gm1_type,
                "record_count": count,
                "base": base,
                "last": last,
            })
            cursor += count

    if not ranges:
        raise ValueError("registry contains no file-backed assets")
    return ranges, cursor


def crosswalk_section1002(raw: bytes, ranges: list[dict[str, Any]], total_records: int) -> dict[str, Any]:
    if len(raw) % 2:
        raise ValueError("section 1002 payload must contain little-endian uint16 values")

    values = [value[0] for value in struct.iter_unpack("<H", raw)]
    if not values:
        raise ValueError("section 1002 payload is empty")

    starts = [item["base"] for item in ranges]
    cell_counts: Counter[int] = Counter()
    local_values: dict[int, set[int]] = defaultdict(set)
    unmapped: Counter[int] = Counter()

    for value in values:
        index = bisect.bisect_right(starts, value) - 1
        if index < 0 or value > ranges[index]["last"]:
            unmapped[value] += 1
            continue
        item = ranges[index]
        cell_counts[index] += 1
        local_values[index].add(value - item["base"])

    resources = []
    for index, item in enumerate(ranges):
        if not cell_counts[index]:
            continue
        local = sorted(local_values[index])
        resources.append({
            "slot": item["slot"],
            "resource_name": item["name"],
            "gm1_type": item["gm1_type"],
            "global_record_range": [item["base"], item["last"]],
            "cells": cell_counts[index],
            "unique_local_records": len(local),
            "local_record_min": local[0],
            "local_record_max": local[-1],
        })

    return {
        "section_id": 1002,
        "element_width": 2,
        "cells": len(values),
        "unique_values": len(set(values)),
        "min_value": min(values),
        "max_value": max(values),
        "registry_total_records": total_records,
        "mapped_cells": sum(cell_counts.values()),
        "unmapped_cells": sum(unmapped.values()),
        "unmapped_values": [
            {"value": value, "cells": count}
            for value, count in sorted(unmapped.items())
        ],
        "referenced_resources": resources,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--registry", type=Path, required=True)
    parser.add_argument("--edition", choices=("original", "hd"), required=True)
    parser.add_argument("--section1002", type=Path, required=True,
                        help="raw decoded section 1002 bytes, not a MAP container")
    args = parser.parse_args()

    ranges, total = load_registry(args.registry, args.edition)
    report = crosswalk_section1002(args.section1002.read_bytes(), ranges, total)
    report["edition"] = args.edition
    print(json.dumps(report, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
