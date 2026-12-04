#!/usr/bin/env python3
"""Audit the three uploaded Stronghold source archive sets without mixing them.

The archives are source inputs only. This tool verifies volume continuity, SHA-256,
RAR container integrity, extraction, resource inventories and MAP parser results.
It does not promote DE/Crusader data into the Stronghold 1 source set.
"""
from __future__ import annotations

import argparse
import collections
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path
from typing import Any

ARCHIVE_SETS = {
    "stronghold_install": ("ARHIVE/Stronghold.part*.rar", 28),
    "original_stronghold_gm1_tgx": ("legacy-original-assets/Stronghold - MAP + GM1.part*.rar", 5),
    "map_gm1_tgx_ed_reference_only": ("ARHIVE/MAP + GM1 + TGX ED.part*.rar", 32),
}
RESOURCE_EXTENSIONS = {
    ".map", ".gm1", ".tgx", ".bik", ".wav", ".bin", ".raw",
    ".bmp", ".pcx", ".jpg", ".jpeg", ".png", ".tga", ".dds",
    ".gif", ".tif", ".tiff", ".mp4", ".avi", ".mpg", ".mpeg", ".mov",
    ".mlb", ".tex", ".sh", ".exe", ".dll", ".dat",
}
SECTION_IDS = ("1001", "1005", "1036", "1037", "1045")


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def image_dimensions(path: Path) -> tuple[int, int] | None:
    """Read dimensions for original TGX and common still-image formats."""
    try:
        with path.open("rb") as stream:
            head = stream.read(32)
            if path.suffix.lower() == ".tgx" and len(head) >= 8:
                width = int.from_bytes(head[0:4], "little")
                height = int.from_bytes(head[4:8], "little")
                if 0 < width <= 8192 and 0 < height <= 8192:
                    return width, height
                return None
            if head[:4] == bytes((137, 80, 78, 71)) and len(head) >= 24:
                return int.from_bytes(head[16:20], "big"), int.from_bytes(head[20:24], "big")
            if head[:3] == b"GIF" and len(head) >= 10:
                return int.from_bytes(head[6:8], "little"), int.from_bytes(head[8:10], "little")
            if head[:2] == b"BM" and len(head) >= 26:
                width = int.from_bytes(head[18:22], "little", signed=True)
                height = abs(int.from_bytes(head[22:26], "little", signed=True))
                return abs(width), height
            if head[:4] == b"DDS " and len(head) >= 20:
                return int.from_bytes(head[16:20], "little"), int.from_bytes(head[12:16], "little")
            if head[:2] == bytes((255, 216)):
                stream.seek(2)
                while True:
                    prefix = stream.read(1)
                    if not prefix:
                        break
                    if prefix != bytes((255,)):
                        continue
                    marker = stream.read(1)
                    while marker == bytes((255,)):
                        marker = stream.read(1)
                    if not marker:
                        break
                    code = marker[0]
                    if code in (0xD8, 0xD9, 0x01) or 0xD0 <= code <= 0xD7:
                        continue
                    length_raw = stream.read(2)
                    if len(length_raw) != 2:
                        break
                    length = int.from_bytes(length_raw, "big")
                    if length < 2:
                        break
                    if code in {0xC0, 0xC1, 0xC2, 0xC3, 0xC5, 0xC6, 0xC7,
                                0xC9, 0xCA, 0xCB, 0xCD, 0xCE, 0xCF}:
                        data = stream.read(min(length - 2, 5))
                        if len(data) >= 5:
                            return int.from_bytes(data[3:5], "big"), int.from_bytes(data[1:3], "big")
                        break
                    stream.seek(length - 2, 1)
    except OSError:
        return None
    return None


def is_visual_candidate(path: str) -> bool:
    name = path.casefold()
    return any(term in name for term in (
        "splash", "background", "frontend", "campaignmap", "siegetrail",
        "logo", "victory", "credits", "briefing", "startup", "title",
        "menu", "intro", "loading", "main", "front", "backdrop", "bg"
    ))


def run_logged(command: list[str], log_path: Path) -> subprocess.CompletedProcess[str]:
    result = subprocess.run(
        command, check=False, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        text=True, encoding="utf-8", errors="replace", stdin=subprocess.DEVNULL,
    )
    log_path.write_text(result.stdout, encoding="utf-8")
    return result


def archive_volume_rows(root: Path, pattern: str, expected_count: int) -> list[dict[str, Any]]:
    paths = list(root.glob(pattern))
    rows: list[dict[str, Any]] = []
    for path in paths:
        match = re.search(r"part(\d+)\.rar$", path.name, re.IGNORECASE)
        if not match:
            raise ValueError(f"unexpected volume filename: {path.name}")
        rows.append({
            "path": path.relative_to(root).as_posix(),
            "part": int(match.group(1)),
            "bytes": path.stat().st_size,
            "sha256": sha256_file(path),
        })
    rows.sort(key=lambda row: row["part"])
    parts = [row["part"] for row in rows]
    expected_parts = list(range(1, expected_count + 1))
    if parts != expected_parts:
        missing = sorted(set(expected_parts) - set(parts))
        extra = sorted(set(parts) - set(expected_parts))
        raise ValueError(
            f"{pattern}: expected parts 1..{expected_count}; "
            f"found={parts}; missing={missing}; extra={extra}"
        )
    return rows


def inventory_tree(root: Path) -> dict[str, Any]:
    rows: list[dict[str, Any]] = []
    counts: collections.Counter[str] = collections.Counter()
    tile_land8: list[dict[str, Any]] = []
    map_paths: list[Path] = []
    visual_candidates: list[dict[str, Any]] = []
    for path in sorted(root.rglob("*")):
        if not path.is_file():
            continue
        extension = path.suffix.lower()
        if extension not in RESOURCE_EXTENSIONS:
            continue
        relative_path = path.relative_to(root).as_posix()
        item = {
            "path": relative_path,
            "bytes": path.stat().st_size,
            "sha256": sha256_file(path),
        }
        if extension in {".tgx", ".bmp", ".jpg", ".jpeg", ".png", ".gif", ".tga", ".dds"}:
            dimensions = image_dimensions(path)
            if dimensions is not None:
                item["width"] = dimensions[0]
                item["height"] = dimensions[1]
                item["pixels"] = dimensions[0] * dimensions[1]
                if is_visual_candidate(relative_path):
                    visual_candidates.append(item)
        rows.append(item)
        counts[extension] += 1
        if extension == ".map":
            map_paths.append(path)
        if path.name.casefold() == "tile_land8.gm1":
            tile_land8.append(item)
    return {
        "asset_count": len(rows),
        "extension_counts": dict(sorted(counts.items())),
        "tile_land8_candidates": tile_land8,
        "visual_candidates": sorted(visual_candidates, key=lambda item: (item.get("pixels", 0), item["bytes"]), reverse=True),
        "assets": rows,
        "_map_paths": map_paths,
        "_visual_candidates": visual_candidates,
    }


def summarize_map_probe(map_paths: list[Path], probe: Path) -> dict[str, Any]:
    rows: list[dict[str, Any]] = []
    failures: list[dict[str, str]] = []
    for path in sorted(map_paths, key=lambda item: item.as_posix().casefold()):
        result = subprocess.run(
            [str(probe), str(path)], check=False, capture_output=True, text=True,
            encoding="utf-8", errors="replace",
        )
        parsed: dict[str, Any] | None = None
        if result.stdout.strip():
            try:
                parsed = json.loads(result.stdout)
            except json.JSONDecodeError as error:
                failures.append({"file": str(path), "error": f"invalid JSON: {error}"})
        if parsed is not None:
            rows.append(parsed)
        if result.returncode != 0:
            failures.append({
                "file": str(path),
                "error": result.stderr.strip() or f"probe exit={result.returncode}",
            })

    section_summary: dict[str, Any] = {}
    for section_id in SECTION_IDS:
        sections = [
            row["sections"][section_id] for row in rows
            if row.get("sections", {}).get(section_id, {}).get("present")
            and row["sections"][section_id].get("decode_ok")
        ]
        if not sections:
            section_summary[section_id] = {"maps": 0}
            continue
        stats = [section["stats"] for section in sections]
        aggregate: dict[str, Any] = {
            "maps": len(stats),
            "element_width": stats[0]["element_width"],
            "elements_per_map": stats[0]["element_count"],
            "min": min(item["min"] for item in stats),
            "max": max(item["max"] for item in stats),
            "zero_count_total": sum(item["zero_count"] for item in stats),
            "sum_total": sum(item["sum"] for item in stats),
            "distinct_per_map_min": min(item["distinct_count"] for item in stats),
            "distinct_per_map_max": max(item["distinct_count"] for item in stats),
            "gt255_total": sum(item["gt255"] for item in stats),
            "ge512_total": sum(item["ge512"] for item in stats),
        }
        if stats[0]["element_width"] == 1:
            aggregate["histogram_total"] = [
                sum(item["histogram"][value] for item in stats)
                for value in range(256)
            ]
        section_summary[section_id] = aggregate

    relations = [
        row["height_relation"] for row in rows
        if row.get("height_relation", {}).get("present")
    ]
    height_relation = {
        "maps": len(relations),
        "compared_tiles_total": sum(item["compared_tiles"] for item in relations),
        "equal_total": sum(item["equal"] for item in relations),
        "section_1005_gt_1045_total": sum(
            item["section_1005_gt_1045"] for item in relations
        ),
        "section_1005_lt_1045_total": sum(
            item["section_1005_lt_1045"] for item in relations
        ),
        "delta_min": min((item["delta_min"] for item in relations), default=None),
        "delta_max": max((item["delta_max"] for item in relations), default=None),
        "delta_sum_total": sum(item["delta_sum"] for item in relations),
        "abs_delta_sum_total": sum(item["abs_delta_sum"] for item in relations),
        "abs_delta_gt_one_total": sum(item["abs_delta_gt_one"] for item in relations),
        "maps_with_any_difference": sum(
            item["equal"] < item["compared_tiles"] for item in relations
        ),
    }
    return {
        "maps_found": len(map_paths),
        "maps_parsed": len(rows),
        "probe_failures": len(failures),
        "failures": failures,
        "mission_maps": sum(
            Path(row["file"]).name.casefold().startswith("mission") for row in rows
        ),
        "sections": section_summary,
        "section_1005_vs_1045": height_relation,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path("."))
    parser.add_argument("--extract-root", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--map-probe", type=Path, required=True)
    args = parser.parse_args()

    root = args.root.resolve()
    extract_root = args.extract_root.resolve()
    output_dir = args.output_dir.resolve()
    probe = args.map_probe.resolve()
    output_dir.mkdir(parents=True, exist_ok=True)
    extract_root.mkdir(parents=True, exist_ok=True)
    if not probe.is_file():
        raise SystemExit(f"MAP probe executable not found: {probe}")

    manifest: dict[str, Any] = {"schema": 2, "archive_sets": {}}
    all_map_paths: list[Path] = []
    all_tile_land8: list[dict[str, Any]] = []
    all_visual_candidates: list[dict[str, Any]] = []
    original_visual_candidates: list[dict[str, Any]] = []
    ed_reference_visual_candidates: list[dict[str, Any]] = []
    errors: list[str] = []

    for set_name, (pattern, expected_count) in ARCHIVE_SETS.items():
        set_report: dict[str, Any] = {
            "expected_volume_count": expected_count,
            "filename_pattern": pattern,
        }
        try:
            volume_rows = archive_volume_rows(root, pattern, expected_count)
            set_report["volume_count"] = len(volume_rows)
            set_report["total_stored_bytes"] = sum(row["bytes"] for row in volume_rows)
            set_report["volumes"] = volume_rows

            first_volume = root / volume_rows[0]["path"]
            test_log = output_dir / f"{set_name}-7z-test.txt"
            test_result = run_logged(["7z", "t", str(first_volume)], test_log)
            set_report["container_test_exit_code"] = test_result.returncode
            set_report["container_test_log"] = test_log.name
            if test_result.returncode != 0:
                raise RuntimeError(
                    f"{set_name}: 7z test failed (see {test_log.name})"
                )

            destination = extract_root / set_name
            destination.mkdir(parents=True, exist_ok=True)
            extract_log = output_dir / f"{set_name}-extract.txt"
            extract_result = run_logged(
                ["7z", "x", str(first_volume), f"-o{destination}", "-y"],
                extract_log,
            )
            set_report["extract_exit_code"] = extract_result.returncode
            set_report["extract_log"] = extract_log.name
            if extract_result.returncode != 0:
                raise RuntimeError(
                    f"{set_name}: extraction failed (see {extract_log.name})"
                )

            inventory = inventory_tree(destination)
            map_paths = inventory.pop("_map_paths")
            visual_candidates = inventory.pop("_visual_candidates")
            set_report["inventory"] = inventory
            set_report["map_count"] = len(map_paths)
            all_map_paths.extend(map_paths)
            all_tile_land8.extend(inventory["tile_land8_candidates"])
            all_visual_candidates.extend(visual_candidates)
            if set_name in {"stronghold_install", "original_stronghold_gm1_tgx"}:
                original_visual_candidates.extend(visual_candidates)
            elif set_name == "map_gm1_tgx_ed_reference_only":
                ed_reference_visual_candidates.extend(visual_candidates)
            manifest["archive_sets"][set_name] = set_report
            print(
                f"{set_name}: volumes={len(volume_rows)} "
                f"bytes={set_report['total_stored_bytes']} "
                f"assets={inventory['asset_count']} maps={len(map_paths)} "
                f"extensions={inventory['extension_counts']}"
            )
        except Exception as error:  # Keep the full evidence report on any failure.
            errors.append(str(error))
            set_report["error"] = str(error)
            manifest["archive_sets"][set_name] = set_report
            print(f"ERROR {set_name}: {error}", file=sys.stderr)

    manifest["tile_land8_candidates"] = all_tile_land8
    manifest["visual_asset_candidates"] = sorted(all_visual_candidates, key=lambda item: (item.get("pixels", 0), item["bytes"]), reverse=True)
    manifest["visual_asset_candidate_count"] = len(all_visual_candidates)
    production_ranked = sorted(original_visual_candidates, key=lambda item: (item.get("pixels", 0), item["bytes"]), reverse=True)
    manifest["best_original_sh1_visual_sources"] = production_ranked[:25]
    manifest["best_original_sh1_visual_source_count"] = len(production_ranked)
    manifest["ed_reference_visual_sources_not_for_original_build"] = sorted(ed_reference_visual_candidates, key=lambda item: (item.get("pixels", 0), item["bytes"]), reverse=True)[:10]
    unique_tile_hashes = sorted({item["sha256"] for item in all_tile_land8})
    manifest["tile_land8_unique_sha256"] = unique_tile_hashes
    manifest["map_probe"] = summarize_map_probe(all_map_paths, probe)
    if manifest["map_probe"]["probe_failures"]:
        errors.append(
            f"MAP probe failed for {manifest['map_probe']['probe_failures']} file(s)"
        )
    manifest["tile_land8_dependency_status"] = "found" if all_tile_land8 else "missing_from_uploaded_archive_sets"
    if not all_tile_land8:
        print("WARN: tile_land8.gm1 is not in these uploaded archives; G3/private source lock remains pending")
    if len(unique_tile_hashes) > 1:
        errors.append("conflicting tile_land8.gm1 hashes found across source sets")

    manifest["errors"] = errors
    manifest["overall_pass"] = not errors
    report_path = output_dir / "source-archive-audit.json"
    report_path.write_text(
        json.dumps(manifest, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    print(
        f"AUDIT {'PASS' if not errors else 'FAIL'}: "
        f"archive_sets={len(manifest['archive_sets'])} "
        f"maps={manifest['map_probe']['maps_parsed']}/"
        f"{manifest['map_probe']['maps_found']} "
        f"tile_land8_candidates={len(all_tile_land8)} "
        f"report={report_path}"
    )
    for error in errors:
        print(f"FAIL: {error}", file=sys.stderr)
    return 0 if not errors else 1


if __name__ == "__main__":
    raise SystemExit(main())
