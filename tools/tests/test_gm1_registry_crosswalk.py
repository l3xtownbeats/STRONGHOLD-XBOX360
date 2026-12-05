#!/usr/bin/env python3
"""Unit tests for the edition-aware MAP 1002 -> GM1 record crosswalk."""
from __future__ import annotations

import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "research"))
from gm1_registry_crosswalk import crosswalk_section1002, load_registry  # noqa: E402

HEADER = (
    "slot,resource_name,kind,gm1_type,"
    "record_count_original,part_zero_record_count_original,"
    "global_record_base_original,global_record_last_original,"
    "record_count_hd,part_zero_record_count_hd,"
    "global_record_base_hd,global_record_last_hd\n"
)
ROWS = (
    "0,tiles_a,asset,3,3,3,0,2,3,3,0,2\n"
    "1,tile_null,placeholder,,0,0,3,,0,0,3,\n"
    "2,tiles_b,asset,5,2,2,3,4,2,2,3,4\n"
)


def test_crosswalk_maps_global_ids_and_reports_unknown_values() -> None:
    with tempfile.TemporaryDirectory(prefix="gm1-registry-test-") as tmp:
        registry = Path(tmp) / "registry.csv"
        registry.write_text(HEADER + ROWS, encoding="utf-8")
        ranges, total = load_registry(registry, "original")
        report = crosswalk_section1002(
            struct.pack("<5H", 0, 2, 3, 4, 5), ranges, total
        )

    assert total == 5
    assert report["cells"] == 5
    assert report["unique_values"] == 5
    assert report["min_value"] == 0
    assert report["max_value"] == 5
    assert report["mapped_cells"] == 4
    assert report["unmapped_cells"] == 1
    assert report["unmapped_values"] == [{"value": 5, "cells": 1}]
    assert report["referenced_resources"] == [
        {
            "slot": 0,
            "resource_name": "tiles_a",
            "gm1_type": 3,
            "global_record_range": [0, 2],
            "cells": 2,
            "unique_local_records": 2,
            "local_record_min": 0,
            "local_record_max": 2,
        },
        {
            "slot": 2,
            "resource_name": "tiles_b",
            "gm1_type": 5,
            "global_record_range": [3, 4],
            "cells": 2,
            "unique_local_records": 2,
            "local_record_min": 0,
            "local_record_max": 1,
        },
    ]


def test_rejects_noncontiguous_registry_ranges() -> None:
    bad_rows = ROWS.replace(
        "2,tiles_b,asset,5,2,2,3,4,2,2,3,4",
        "2,tiles_b,asset,5,2,2,4,5,2,2,4,5",
    )
    with tempfile.TemporaryDirectory(prefix="gm1-registry-gap-") as tmp:
        registry = Path(tmp) / "registry.csv"
        registry.write_text(HEADER + bad_rows, encoding="utf-8")
        try:
            load_registry(registry, "hd")
        except ValueError as exc:
            assert "discontinuity" in str(exc)
        else:
            raise AssertionError("noncontiguous registry range was accepted")


def test_rejects_odd_section_payload() -> None:
    with tempfile.TemporaryDirectory(prefix="gm1-registry-odd-") as tmp:
        registry = Path(tmp) / "registry.csv"
        registry.write_text(HEADER + ROWS, encoding="utf-8")
        ranges, total = load_registry(registry, "hd")
    try:
        crosswalk_section1002(b"\x00", ranges, total)
    except ValueError as exc:
        assert "uint16" in str(exc)
    else:
        raise AssertionError("odd-byte section payload was accepted")


def main() -> int:
    test_crosswalk_maps_global_ids_and_reports_unknown_values()
    test_rejects_noncontiguous_registry_ranges()
    test_rejects_odd_section_payload()
    print("PASS: edition-aware MAP 1002 GM1 registry crosswalk")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
