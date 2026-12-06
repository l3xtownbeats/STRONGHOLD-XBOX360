#!/usr/bin/env python3
"""Audit DE Sprite numeric suffixes against known legacy Stronghold GM1 ID ranges.

This is an index-candidate probe only. It does not prove visual or semantic
identity, and must never be used as a runtime crosswalk without a pixel oracle.
"""
from __future__ import annotations
import argparse
import collections
import json
from pathlib import Path
from typing import Any

GM1_RANGES = {
    "tile_land8": {"resource": "tile_land8.gm1", "first_id": 0, "last_id": 511},
    "tile_chevrons": {"resource": "tile_chevrons.gm1", "first_id": 512, "last_id": 1023},
    "tile_sea8": {"resource": "tile_sea8.gm1", "first_id": 1024, "last_id": 2083},
    "tile_cliffs": {"resource": "tile_cliffs.gm1", "first_id": 5717, "last_id": 5765},
    "tile_land3": {"resource": "tile_land3.gm1", "first_id": 5838, "last_id": 6152},
    "tile_goods": {"resource": "tile_goods.gm1", "first_id": 6215, "last_id": 7246},
}

def split_sprite_name(name: str) -> tuple[str, int] | None:
    parts = name.rsplit(" ", 1)
    if len(parts) != 2 or not parts[0].startswith("tile_") or not parts[1].isdigit():
        return None
    return parts[0], int(parts[1])

def summarize_group(records: list[dict[str, Any]], spec: dict[str, Any]) -> dict[str, Any]:
    ids = []
    dimensions = collections.Counter()
    atlas_counts = collections.Counter()
    for row in records:
        parsed = split_sprite_name(str(row.get("name", "")))
        if parsed is None:
            continue
        _, suffix = parsed
        ids.append(suffix)
        rect = row.get("rect") or {}
        dimensions[(rect.get("width"), rect.get("height"))] += 1
        texture = row.get("texture") or {}
        atlas_counts[str(texture.get("name") or "<unresolved>")] += 1
    unique_ids = sorted(set(ids))
    first, last = spec["first_id"], spec["last_id"]
    expected_count = last - first + 1
    expected_suffixes = set(range(1, expected_count + 1))
    unique_set = set(unique_ids)
    matched = unique_set & expected_suffixes
    missing = expected_suffixes - unique_set
    extra = unique_set - expected_suffixes
    exact = len(ids) == expected_count and unique_ids == list(range(1, expected_count + 1))
    verdict = ("INDEX_CANDIDATE_NOT_PROVEN" if exact else
               "PARTIAL_OR_EXPANDED_NAMESPACE_NO_DIRECT_CROSSWALK" if matched else
               "NO_INDEX_OVERLAP")
    return {
        **spec,
        "expected_record_count": expected_count,
        "sprite_records": len(ids),
        "unique_suffixes": len(unique_ids),
        "suffix_min": min(unique_ids) if unique_ids else None,
        "suffix_max": max(unique_ids) if unique_ids else None,
        "candidate_global_id_formula": f"{first} + (suffix - 1)",
        "suffixes_matching_expected_1_based_domain": len(matched),
        "expected_suffixes_missing": len(missing),
        "suffixes_outside_expected_domain": len(extra),
        "duplicate_suffix_records": len(ids) - len(unique_ids),
        "exact_count_and_suffix_match": exact,
        "verdict": verdict,
        "rect_dimensions_top10": [
            {"width": w, "height": h, "count": count}
            for (w, h), count in dimensions.most_common(10)
        ],
        "texture_name_counts": dict(atlas_counts.most_common(10)),
        "visual_or_semantic_validation": "NOT_RUN_PIXEL_ORACLE_REQUIRED",
    }

def build_report(audit: dict[str, Any]) -> dict[str, Any]:
    sprites = audit.get("unity", {}).get("sprite", [])
    grouped = collections.defaultdict(list)
    other_tile_groups = collections.Counter()
    for row in sprites:
        parsed = split_sprite_name(str(row.get("name", "")))
        if parsed is None:
            continue
        group, _ = parsed
        if group in GM1_RANGES:
            grouped[group].append(row)
        else:
            other_tile_groups[group] += 1
    results = {name: summarize_group(grouped.get(name, []), spec)
               for name, spec in GM1_RANGES.items()}
    return {
        "schema": 1,
        "input": {
            "sprite_records": len(sprites),
            "sprite_parse_errors": sum("error" in row for row in sprites),
        },
        "registry": results,
        "other_tile_groups": dict(sorted(other_tile_groups.items())),
        "aggregate": {
            "exact_index_candidate_groups": [
                name for name, result in results.items() if result["exact_count_and_suffix_match"]
            ],
            "partial_or_expanded_groups": [
                name for name, result in results.items()
                if result["verdict"] == "PARTIAL_OR_EXPANDED_NAMESPACE_NO_DIRECT_CROSSWALK"
            ],
            "sprite_records_in_six_registry_groups": sum(r["sprite_records"] for r in results.values()),
            "sprite_records_in_other_tile_groups": sum(other_tile_groups.values()),
        },
        "acceptance_policy": (
            "No runtime crosswalk is accepted from names/counts alone. Require exact Sprite pixel "
            "extraction, comparison with every relevant GM1 record, alpha/offset semantics, and MAP "
            "global-ID sampling before DIRECT_REPLACE or OFFLINE_CONVERT promotion."
        ),
    }

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True, help="metadata-only de-assets-audit.json")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    audit = json.loads(args.input.read_text(encoding="utf-8"))
    report = build_report(audit)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(report["aggregate"], ensure_ascii=False))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
