#!/usr/bin/env python3
"""Merge the full TYPE_TILE base+overlay pixel probe into the summary audit.

This is a metadata-only reporting step. It deliberately keeps the DE Sprite
association as a candidate and never authorizes runtime global-ID promotion.
"""
from __future__ import annotations

import argparse
import json
import math
from pathlib import Path
from typing import Any


def _finite_number(value: Any, label: str, minimum: float, maximum: float) -> float:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ValueError(f"{label} must be a numeric value")
    number = float(value)
    if not math.isfinite(number) or number < minimum or number > maximum:
        raise ValueError(f"{label} is outside [{minimum}, {maximum}]")
    return number


def merge_reports(crosswalk: dict[str, Any], geometry: dict[str, Any]) -> dict[str, Any]:
    """Merge validated tile_goods component metrics without accepting ID mapping."""
    if crosswalk.get("runtime_promotion") is not False:
        raise ValueError("crosswalk runtime_promotion must remain false")
    if crosswalk.get("release_promotion") is not False:
        raise ValueError("crosswalk release_promotion must remain false")
    if geometry.get("runtime_promotion") is not False:
        raise ValueError("geometry runtime_promotion must remain false")

    results = crosswalk.get("results")
    sources = crosswalk.get("sources", {}).get("hd_gm1", {})
    groups = geometry.get("groups")
    if not isinstance(results, dict) or not isinstance(groups, dict):
        raise ValueError("missing crosswalk results or geometry groups")
    if "tile_goods" not in results or "tile_goods" not in groups:
        raise ValueError("tile_goods is missing from one of the source reports")

    source = sources.get("tile_goods")
    group = groups["tile_goods"]
    if not isinstance(source, dict) or not isinstance(group, dict):
        raise ValueError("tile_goods source metadata has invalid shape")

    expected = 1032
    for field in ("record_count",):
        if source.get(field) != expected:
            raise ValueError(f"source tile_goods {field} must be {expected}")
    for field in ("count", "de_sprite_count", "hd_decoded_count"):
        if group.get(field) != expected:
            raise ValueError(f"geometry tile_goods {field} must be {expected}")
    if source.get("data_type") != 3:
        raise ValueError("tile_goods source must be GM1 TYPE_TILE (3)")
    if group.get("hd_gm1_sha256") != source.get("sha256"):
        raise ValueError("tile_goods GM1 SHA-256 differs between reports")

    layout = group.get("multipart_layout")
    if not isinstance(layout, dict):
        raise ValueError("tile_goods multipart layout is missing")
    if layout.get("group_count") != 258 or layout.get("records_per_group") != 4:
        raise ValueError("tile_goods must contain 258 groups of four records")
    if layout.get("metadata_validation") != "PASS_CONTIGUOUS_PARTS_0_TO_3":
        raise ValueError("tile_goods part metadata was not validated")
    if layout.get("de_sprite_group_association") != "CANDIDATE_ORDER_ONLY_NOT_PROVEN":
        raise ValueError("tile_goods DE group association must remain candidate-only")

    alpha = group.get("alpha_iou")
    colour = group.get("colour")
    if not isinstance(alpha, dict) or not isinstance(colour, dict):
        raise ValueError("tile_goods pixel metrics are missing")
    validated_alpha = {
        key: _finite_number(alpha.get(key), f"alpha_iou.{key}", 0.0, 1.0)
        for key in ("mean", "median", "p10", "p90", "minimum", "maximum")
    }
    validated_colour = {
        key: _finite_number(colour.get(key), f"colour.{key}", 0.0, 255.0)
        for key in ("mean_mae_0_255", "median_mae_0_255")
    }
    for key in ("mean_correlation", "median_correlation"):
        validated_colour[key] = _finite_number(colour.get(key), f"colour.{key}", -1.0, 1.0)

    per_record = group.get("per_record")
    if not isinstance(per_record, list) or len(per_record) != expected:
        raise ValueError("tile_goods per_record audit must contain all 1,032 rows")
    for index, row in enumerate(per_record):
        if not isinstance(row, dict):
            raise ValueError(f"tile_goods per_record[{index}] is invalid")
        if row.get("gm1_record") != index or row.get("de_suffix") != index + 1:
            raise ValueError(f"tile_goods per-record order mismatch at {index}")

    merged = dict(crosswalk)
    merged_results = dict(results)
    previous = results["tile_goods"]
    merged_goods = dict(previous)
    merged_goods.update({
        "status": "PER_RECORD_BASE_PLUS_OVERLAY_PIXEL_AUDIT_COMPLETE_NOT_RUNTIME_ACCEPTED",
        "record_count": expected,
        "data_type": 3,
        "sprite_count": expected,
        "component_method": (
            "Each GM1 TYPE_TILE component includes the 512-byte RGB555 base "
            "diamond prefix plus its RLE overlay; the exported canvas uses the "
            "decoded width and height including tile_offset_y."
        ),
        "decoded_component_count": group.get("hd_decoded_count"),
        "exact_dimension_matches": group.get("exact_dimension_matches"),
        "alpha_iou": validated_alpha,
        "colour": validated_colour,
        "multipart_layout": {
            "group_count": layout["group_count"],
            "records_per_group": layout["records_per_group"],
            "metadata_validation": layout["metadata_validation"],
            "de_sprite_group_association": "CANDIDATE_ORDER_ONLY_NOT_PROVEN",
        },
        "runtime_global_id_mapping_accepted": False,
        "note": (
            "All 1,032 GM1 records were pixel-compared individually after "
            "exporting base prefix plus RLE overlay. Best scale and translation "
            "are fitted independently per record; these metrics are geometric "
            "candidate evidence only. They do not prove that the 258 multipart "
            "groups correspond in order to the 1,032 DE Sprites, establish "
            "global MAP IDs, or validate composed in-game rendering."
        ),
    })
    merged_results["tile_goods"] = merged_goods
    merged["results"] = merged_results
    merged["runtime_promotion"] = False
    merged["release_promotion"] = False
    merged["acceptance"] = (
        "No DE Sprite is assigned a runtime global GM1 ID by this report alone. "
        "tile_goods has per-record base+overlay pixel evidence only; multipart "
        "group association and MAP/Xenos runtime validation remain open."
    )
    return merged


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--crosswalk", type=Path, required=True)
    parser.add_argument("--geometry", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    crosswalk = json.loads(args.crosswalk.read_text(encoding="utf-8"))
    geometry = json.loads(args.geometry.read_text(encoding="utf-8"))
    result = merge_reports(crosswalk, geometry)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temporary = args.output.with_name(args.output.name + ".tmp")
    temporary.write_text(
        json.dumps(result, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    temporary.replace(args.output)
    goods = result["results"]["tile_goods"]
    print(json.dumps({
        "status": goods["status"],
        "records": goods["record_count"],
        "mean_alpha_iou": goods["alpha_iou"]["mean"],
        "multipart_groups": goods["multipart_layout"]["group_count"],
        "runtime_promotion": result["runtime_promotion"],
        "release_promotion": result["release_promotion"],
    }, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
