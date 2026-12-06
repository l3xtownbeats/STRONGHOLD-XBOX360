#!/usr/bin/env python3
"""Compare selected DE Unity Sprite crops with source HD GM1 records.

The result is research evidence only. Matching names/counts or heuristic image
similarity never promotes a runtime global-ID crosswalk.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import struct
from pathlib import Path
from typing import Any

import numpy as np
from PIL import Image

EXPECTED_GM1 = {
    "tile_land8": {"bytes": 366384, "sha256": "b7a702935eb30954859b3b3a28cfe8dd1d6bd1ceec96ed73feefdaccd2b450a7", "type": 3, "count": 512},
    "tile_chevrons": {"bytes": 509016, "sha256": "3922f7240d20eabf79153563d92275a191595841d2ab204a6cb3926c5dab113a", "type": 5, "count": 512},
    "tile_goods": {"bytes": 1053252, "sha256": "098e1a60834da0d6aa8e838009f67d94fde73bc38a587cea67bb2e7d8f0bc4b7", "type": 3, "count": 1032},
}


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def parse_gm1_header(path: Path) -> dict[str, Any]:
    data = path.read_bytes()
    if len(data) < 88 + 5120:
        raise ValueError(f"{path}: truncated GM1 header")
    count = struct.unpack_from("<I", data, 12)[0]
    gm1_type = struct.unpack_from("<I", data, 20)[0]
    offsets = 88 + 5120
    sizes = offsets + count * 4
    headers = sizes + count * 4
    payload = headers + count * 16
    if count == 0 or count > 2048 or payload > len(data):
        raise ValueError(f"{path}: invalid GM1 table bounds")
    records = []
    for index in range(count):
        entry_offset = struct.unpack_from("<I", data, offsets + index * 4)[0]
        entry_size = struct.unpack_from("<I", data, sizes + index * 4)[0]
        h = struct.unpack_from("<HHHHBBHBBBB", data, headers + index * 16)
        if entry_offset > len(data) - payload or entry_size > len(data) - payload - entry_offset:
            raise ValueError(f"{path}: record {index} out of bounds")
        records.append({
            "index": index, "entry_offset": entry_offset, "entry_size": entry_size,
            "width": h[0], "height": h[1], "offset_x": h[2], "offset_y": h[3],
            "part": h[4], "parts": h[5], "tile_offset_y": h[6],
            "direction": h[7], "horizontal_offset": h[8], "part_width": h[9],
            "color": h[10],
        })
    return {
        "path": path.name, "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        "data_type": gm1_type, "record_count": count, "payload_offset": payload,
        "records": records,
    }


def load_raw_rgba(path: Path, width: int, height: int) -> np.ndarray:
    raw = path.read_bytes()
    expected = width * height * 4
    if len(raw) != expected:
        raise ValueError(f"{path}: expected {expected} RGBA bytes, got {len(raw)}")
    return np.frombuffer(raw, dtype=np.uint8).reshape((height, width, 4)).copy()


def metrics(a: np.ndarray, b: np.ndarray) -> dict[str, Any]:
    if a.shape != b.shape:
        raise ValueError(f"image shape mismatch: {a.shape} vs {b.shape}")
    aa = a[:, :, 3] >= 128
    ba = b[:, :, 3] >= 128
    union = int(np.logical_or(aa, ba).sum())
    intersection = int(np.logical_and(aa, ba).sum())
    alpha_iou = float(intersection / union) if union else 1.0
    overlap = np.logical_and(aa, ba)
    rgb_mae = float(np.abs(a[:, :, :3].astype(np.int16) - b[:, :, :3].astype(np.int16))[overlap].mean()) if overlap.any() else 255.0
    rgba_mae = float(np.abs(a.astype(np.int16) - b.astype(np.int16)).mean())
    return {
        "rgba_mae": rgba_mae,
        "rgb_mae_on_alpha_intersection": rgb_mae,
        "alpha_iou": alpha_iou,
        "exact_rgba": bool(np.array_equal(a, b)),
    }


def summarize(values: list[dict[str, Any]]) -> dict[str, Any]:
    if not values:
        return {"count": 0}
    return {
        "count": len(values),
        "exact_rgba_matches": sum(v["exact_rgba"] for v in values),
        "rgba_mae_mean": float(np.mean([v["rgba_mae"] for v in values])),
        "rgba_mae_median": float(np.median([v["rgba_mae"] for v in values])),
        "rgb_mae_mean": float(np.mean([v["rgb_mae_on_alpha_intersection"] for v in values])),
        "alpha_iou_mean": float(np.mean([v["alpha_iou"] for v in values])),
        "alpha_iou_median": float(np.median([v["alpha_iou"] for v in values])),
    }


def compare_chevrons(sprite_root: Path, gm1_root: Path, gm1_meta: dict[str, Any]) -> dict[str, Any]:
    rows = []
    random_rows = []
    n = gm1_meta["record_count"]
    gm_records = gm1_meta["records"]
    sprite_arrays: list[np.ndarray] = []
    gm_arrays: list[np.ndarray] = []
    for index in range(n):
        s_path = sprite_root / "tile_chevrons" / f"{index + 1:04d}.png"
        m = gm_records[index]
        raw_path = gm1_root / "chevrons" / f"record_{index:04d}.rgba"
        with Image.open(s_path) as im:
            s = np.asarray(im.convert("RGBA"), dtype=np.uint8)
        g = load_raw_rgba(raw_path, m["width"], m["height"])
        if s.shape != g.shape:
            resized = np.asarray(Image.fromarray(s, "RGBA").resize(
                (m["width"], m["height"]), Image.Resampling.BILINEAR), dtype=np.uint8)
        else:
            resized = s
        direct = metrics(resized, g)
        orientation = {"identity": direct}
        orientation["flip_lr"] = metrics(np.fliplr(resized).copy(), g)
        orientation["flip_tb"] = metrics(np.flipud(resized).copy(), g)
        orientation["rotate180"] = metrics(np.flipud(np.fliplr(resized)).copy(), g)
        best_name, best = min(orientation.items(), key=lambda item: item[1]["rgba_mae"])
        rows.append({
            "sprite_suffix": index + 1,
            "gm1_record": index,
            "sprite_dimensions": [int(s.shape[1]), int(s.shape[0])],
            "gm1_dimensions": [m["width"], m["height"]],
            "same_index": direct,
            "best_orientation": best_name,
            "best_orientation_metrics": best,
        })
        sprite_arrays.append(resized)
        gm_arrays.append(g)

    rng = np.random.default_rng(20261206)
    for _ in range(32):
        permutation = rng.permutation(n)
        pair_metrics = []
        for index, gm_index in enumerate(permutation):
            a = sprite_arrays[index]
            b = gm_arrays[int(gm_index)]
            if a.shape == b.shape:
                pair_metrics.append(metrics(a, b))
        random_rows.append(summarize(pair_metrics))

    direct_summary = summarize([row["same_index"] for row in rows])
    best_summary = summarize([row["best_orientation_metrics"] for row in rows])
    random_means = [row.get("rgba_mae_mean", 999.0) for row in random_rows]
    return {
        "status": "PIXEL_COMPARISON_COMPLETE_NOT_RUNTIME_ACCEPTED",
        "sprite_count": n,
        "gm1_record_count": n,
        "sprite_texture": "AllTileSprites",
        "same_index_direct": direct_summary,
        "same_index_best_simple_orientation": best_summary,
        "best_orientation_counts": {
            name: sum(row["best_orientation"] == name for row in rows)
            for name in ("identity", "flip_lr", "flip_tb", "rotate180")
        },
        "random_permutation_baseline": {
            "trials": len(random_rows),
            "rgba_mae_mean_of_trial_means": float(np.mean(random_means)),
            "rgba_mae_median_of_trial_means": float(np.median(random_means)),
            "trial_means": random_means,
        },
        "index_order_signal": (
            "SAME_INDEX_BETTER_THAN_RANDOM" if direct_summary["rgba_mae_mean"] < float(np.mean(random_means))
            else "NO_CLEAR_SAME_INDEX_PIXEL_SIGNAL"
        ),
        "records": rows,
        "policy": "This is a source-image comparison only; no global-ID crosswalk is accepted without MAP sampling, exact geometry/offset semantics and Xenos rendering validation.",
    }


def compare_land8(sprite_root: Path, gm1_root: Path, gm1_meta: dict[str, Any]) -> dict[str, Any]:
    rows = list(csv.DictReader((gm1_root / "land8" / "c-manifest.csv").open(encoding="utf-8")))
    if len(rows) != gm1_meta["record_count"]:
        raise ValueError("tile_land8 C exporter record count mismatch")
    sprites = []
    gm_images = []
    heights = []
    for index, row in enumerate(rows):
        with Image.open(sprite_root / "tile_land8" / f"{index + 1:04d}.png") as im:
            sprites.append(im.convert("RGBA").copy())
        width, height = int(row["width"]), int(row["height"])
        gm_images.append(load_raw_rgba(gm1_root / "land8" / f"c_group_{index:04d}.rgba", width, height))
        heights.append(height)

    best = (999.0, None)
    for x in range(5):
        for y in range(12):
            scores = []
            valid = True
            for index, sprite in enumerate(sprites):
                height = heights[index]
                crop_w, crop_h = 60, 2 * height
                if x + crop_w > sprite.width or y + crop_h > sprite.height:
                    valid = False
                    break
                crop = sprite.crop((x, y, x + crop_w, y + crop_h))
                scaled = np.asarray(crop.resize((30, height), Image.Resampling.BILINEAR), dtype=np.uint8)
                scores.append(metrics(scaled, gm_images[index])["rgba_mae"])
            if valid:
                score = float(np.mean(scores))
                if score < best[0]:
                    best = (score, {"crop_x": x, "crop_y": y, "crop_width": 60, "scale": "2x to 30px width"})

    if best[1] is None:
        return {"status": "GEOMETRY_TRANSFORM_NOT_FOUND", "record_count": len(rows)}
    x, y = best[1]["crop_x"], best[1]["crop_y"]
    aligned = []
    for index, sprite in enumerate(sprites):
        height = heights[index]
        crop = sprite.crop((x, y, x + 60, y + 2 * height))
        aligned.append(np.asarray(crop.resize((30, height), Image.Resampling.BILINEAR), dtype=np.uint8))

    same = [metrics(aligned[i], gm_images[i]) for i in range(len(rows))]
    rng = np.random.default_rng(20261206)
    random_means = []
    for _ in range(32):
        permutation = rng.permutation(len(rows))
        pair_scores = [
            metrics(aligned[i], gm_images[int(j)])["rgba_mae"]
            for i, j in enumerate(permutation)
            if gm_images[i].shape == gm_images[int(j)].shape
        ]
        if pair_scores:
            random_means.append(float(np.mean(pair_scores)))
    same_summary = summarize(same)
    random_mean = float(np.mean(random_means)) if random_means else None
    return {
        "status": "HEURISTIC_2X_GEOMETRY_ONLY_NOT_RUNTIME_ACCEPTED",
        "record_count": len(rows),
        "sprite_dimensions": "64x37..41",
        "gm1_dimensions": "30x16..18 with per-record tile_offset_y",
        "best_global_transform": best[1],
        "same_index_metrics": same_summary,
        "random_permutation_rgba_mae_mean": random_mean,
        "same_index_better_than_random": bool(random_mean is not None and same_summary["rgba_mae_mean"] < random_mean),
        "policy": "The crop/scale transform is fitted offline; it is not a proven renderer transform or a production global-ID mapping.",
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sprite-root", type=Path, required=True, help="directory containing tile_land8/, tile_chevrons/, tile_goods/")
    parser.add_argument("--gm1-root", type=Path, required=True, help="directory containing tile_land8.gm1, tile_chevrons.gm1, tile_goods.gm1")
    parser.add_argument("--decoded-root", type=Path, required=True, help="directory containing land8/ and chevrons/ raw decode outputs")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    source_files = {}
    gm1_meta = {}
    for name, expected in EXPECTED_GM1.items():
        path = args.gm1_root / f"{name}.gm1"
        actual_sha = sha256_file(path)
        actual_bytes = path.stat().st_size
        if actual_sha != expected["sha256"] or actual_bytes != expected["bytes"]:
            raise ValueError(f"{name}.gm1 source identity mismatch: {actual_bytes} bytes / {actual_sha}")
        meta = parse_gm1_header(path)
        if meta["data_type"] != expected["type"] or meta["record_count"] != expected["count"]:
            raise ValueError(f"{name}.gm1 header identity mismatch")
        source_files[name] = {
            "path": f"Stronghold HD/gm/{name}.gm1",
            "bytes": actual_bytes,
            "sha256": actual_sha,
            "data_type": meta["data_type"],
            "record_count": meta["record_count"],
        }
        gm1_meta[name] = meta

    chevrons = compare_chevrons(args.sprite_root, args.decoded_root, gm1_meta["tile_chevrons"])
    land8 = compare_land8(args.sprite_root, args.decoded_root, gm1_meta["tile_land8"])
    goods = gm1_meta["tile_goods"]
    report = {
        "schema": "de_sprite_hd_gm1_pixel_audit_v1",
        "sources": {
            "de_sprite_manifest_sha256": sha256_file(args.sprite_root / "sprite-export-manifest.json"),
            "hd_gm1": source_files,
        },
        "results": {
            "tile_land8": land8,
            "tile_chevrons": chevrons,
            "tile_goods": {
                "status": "MULTIPART_COMPOSITION_NOT_YET_PIXEL_AUDITED",
                "record_count": goods["record_count"],
                "data_type": goods["data_type"],
                "sprite_count": len(list((args.sprite_root / "tile_goods").glob("*.png"))),
                "note": "The 1,032 GM1 records contain multipart objects; compare individual parts and/or reference-composed groups before mapping them to the 1,032 DE Sprites.",
            },
        },
        "runtime_promotion": False,
        "release_promotion": False,
        "acceptance": "No DE Sprite is assigned a runtime global GM1 ID by this report alone.",
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps({
        "tile_land8": {k: land8.get(k) for k in ("status", "best_global_transform", "same_index_better_than_random")},
        "tile_chevrons": {k: chevrons.get(k) for k in ("status", "same_index_direct", "index_order_signal")},
        "tile_goods": report["results"]["tile_goods"]["status"],
    }, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
