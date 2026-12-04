#!/usr/bin/env python3
"""Build a metadata-only inventory of original Stronghold MAP sections.

The host utility parses all MAP containers and decodes selected candidate
sections with the project's production parser. No MAP payload is copied.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shlex
import subprocess
import tempfile
from collections import Counter, defaultdict
from pathlib import Path


SOURCE_COMMIT = "71d3638a3cb9a9bb6657364efa9e4a65cb194aa9"
EXECUTABLE_SHA256 = "28e538e3d0a116ac3637d1bb20abbc80d4577a66f7ce6812e4408c9dd5718459"


def parse_fields(fields: list[str]) -> dict[str, str]:
    result = {}
    for field in fields:
        if "=" in field:
            key, value = field.split("=", 1)
            result[key] = value
    return result


def parse_pairs(value: str) -> Counter[int]:
    counts: Counter[int] = Counter()
    for pair in value.split(",") if value else []:
        if pair:
            number, count = pair.split(":", 1)
            counts[int(number)] += int(count)
    return counts


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--maps-dir", type=Path, required=True)
    parser.add_argument("--repo-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cc", default="cc")
    args = parser.parse_args()

    repo = args.repo_root.resolve()
    maps_dir = args.maps_dir.resolve()
    c_source = repo / "tools/research/map_section_inventory.c"
    map_dir_c = repo / "xbox360/map_directory.c"
    blast_c = repo / "xbox360/third_party/zlib_blast/blast.c"
    for required in (c_source, map_dir_c, blast_c):
        if not required.is_file():
            raise SystemExit(f"required source missing: {required}")

    with tempfile.TemporaryDirectory(prefix="stronghold-map-sections-") as temp:
        executable = Path(temp) / "map_section_inventory"
        command = shlex.split(args.cc) + [
            "-std=c17", "-O2", "-Wall", "-Wextra", "-Werror",
            f"-I{repo / 'xbox360'}",
            str(c_source), str(map_dir_c), str(blast_c),
            "-o", str(executable),
        ]
        subprocess.run(command, check=True)
        run = subprocess.run(
            [str(executable), str(maps_dir)],
            check=True, capture_output=True, text=True,
        )

    maps = {}
    section_rows: dict[int, list[dict]] = defaultdict(list)
    failures = []
    for line in run.stdout.splitlines():
        fields = line.split("\t")
        if fields[0] == "FAIL" or fields[0] == "SECFAIL":
            failures.append(line)
            continue
        if fields[0] == "MAP":
            path = Path(fields[1])
            meta = parse_fields(fields[2:])
            sections = []
            for item in meta["ids"].split(","):
                section_id, dimensions = item.split(":", 1)
                unpacked, stored, compression = map(int, dimensions.split("/"))
                sections.append({
                    "id": int(section_id),
                    "uncompressed_bytes": unpacked,
                    "stored_bytes": stored,
                    "compression": compression,
                })
            raw = path.read_bytes()
            maps[path.name] = {
                "bytes": len(raw),
                "sha256": hashlib.sha256(raw).hexdigest(),
                "section_count": int(meta["sections"]),
                "sections": sections,
            }
            continue
        if fields[0] == "SEC":
            path = Path(fields[1])
            section_id = int(fields[2])
            meta = parse_fields(fields[3:])
            row = {
                "map": path.name,
                "uncompressed_bytes": int(meta["uncomp"]),
                "stored_bytes": int(meta["stored"]),
                "compression": int(meta["compression"]),
                "element_width": int(meta["width"]),
                "value_count": int(meta["values"]),
                "min": int(meta["min"]),
                "max": int(meta["max"]),
                "zero_count": int(meta["zeros"]),
                "unique_values": int(meta["unique"]),
                "crc_valid": meta["crc"] == "1",
            }
            row["_histogram"] = parse_pairs(meta.get("hist", ""))
            section_rows[section_id].append(row)

    if failures:
        raise SystemExit("section inspection failures:\n" + "\n".join(failures[:20]))
    if len(maps) != 63:
        raise SystemExit(f"expected 63 original MAP files, found {len(maps)}")

    selected = {}
    for section_id, rows in sorted(section_rows.items()):
        histogram: Counter[int] = Counter()
        if not all(row["crc_valid"] for row in rows):
            raise SystemExit(f"section {section_id} has a CRC mismatch")
        for row in rows:
            histogram.update(row.pop("_histogram"))
        summary = {
            "maps_present": len(rows),
            "uncompressed_sizes": sorted({x["uncompressed_bytes"] for x in rows}),
            "stored_size_min": min(x["stored_bytes"] for x in rows),
            "stored_size_max": max(x["stored_bytes"] for x in rows),
            "compression_values": sorted({x["compression"] for x in rows}),
            "element_widths": sorted({x["element_width"] for x in rows}),
            "all_crc_valid": all(x["crc_valid"] for x in rows),
            "per_map_unique_count_sum": sum(x["unique_values"] for x in rows),
            "per_map_zero_count_sum": sum(x["zero_count"] for x in rows),
            "global_min": min(x["min"] for x in rows),
            "global_max": max(x["max"] for x in rows),
            "per_map": rows,
        }
        if histogram:
            summary["global_unique_values"] = len(histogram)
            summary["global_value_count"] = sum(histogram.values())
            summary["value_histogram"] = [
                [value, count] for value, count in sorted(histogram.items())
            ]
            summary["top_values"] = [
                [value, count] for value, count in histogram.most_common(24)
            ]
        selected[str(section_id)] = summary

    presence = Counter()
    for meta in maps.values():
        for section in meta["sections"]:
            presence[section["id"]] += 1

    report = {
        "schema": "stronghold1-map-section-corpus-audit-v1",
        "source_commit": SOURCE_COMMIT,
        "executable_sha256": EXECUTABLE_SHA256,
        "map_directory": maps_dir.name,
        "map_count": len(maps),
        "total_map_bytes": sum(x["bytes"] for x in maps.values()),
        "all_map_containers_parsed": True,
        "decoded_section_ids": sorted(selected),
        "section_presence": {str(k): v for k, v in sorted(presence.items())},
        "maps": maps,
        "selected_section_statistics": selected,
        "interpretation_boundary": (
            "Numeric distributions and structural facts only. No semantic "
            "meaning is assigned to a MAP section solely from section ID or "
            "cross-title documentation."
        ),
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "status": "PASS",
        "maps": report["map_count"],
        "section_ids": report["decoded_section_ids"],
        "section_1002_max": selected["1002"]["global_max"],
        "section_1003_unique": selected["1003"].get("global_unique_values"),
        "section_1005_unique": selected["1005"].get("global_unique_values"),
        "section_1036_max": selected["1036"]["global_max"],
        "section_1037_unique": selected["1037"].get("global_unique_values"),
        "section_1045_max": selected["1045"]["global_max"],
        "output": str(args.output),
    }, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
