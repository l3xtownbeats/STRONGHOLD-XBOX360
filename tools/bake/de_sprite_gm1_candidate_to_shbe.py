#!/usr/bin/env python3
"""Bake selected DE Unity Sprite crops into deterministic SHBE v1 candidate pages.

This is a research-only offline resource bake. Sprite suffix -> GM1 global ID
relations remain candidate mappings and are never enabled in the retail runtime.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import zlib
from pathlib import Path, PurePosixPath
from typing import Any

from PIL import Image
import numpy as np

GROUPS = {
    "tile_land8": {"count": 512, "global_base": 0, "source_gm1": "tile_land8.gm1"},
    "tile_chevrons": {"count": 512, "global_base": 512, "source_gm1": "tile_chevrons.gm1"},
    "tile_goods": {"count": 1032, "global_base": 6215, "source_gm1": "tile_goods.gm1"},
}
GROUP_ORDER = {name: index for index, name in enumerate(GROUPS)}
# Full DE audit also exports these three not-yet-mapped groups. They are
# validated as source rows but deliberately excluded from this candidate bake.
EXTRA_AUDIT_GROUPS = {"tile_sea8", "tile_cliffs", "tile_land3"}
PAGE_SIZE = 1024
GUTTER = 2
MAX_PAGES = 16
SHBE_HEADER = struct.Struct(">4sHHII")
SHBE_PREFIX = struct.Struct(">II")
SHBE_MAGIC = b"SHBE"
SHBE_VERSION = 1
SHBE_KIND_RGBA8 = 2
PNG_SHA_RE = re.compile(r"^[0-9a-f]{64}$")


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def safe_source(root: Path, relative: str) -> Path:
    item = PurePosixPath(relative)
    if item.is_absolute() or not item.parts or any(part in ("", ".", "..") for part in item.parts):
        raise ValueError(f"unsafe Sprite crop path: {relative}")
    path = (root / Path(*item.parts)).resolve(strict=True)
    if not path.is_relative_to(root.resolve()) or not path.is_file():
        raise ValueError(f"Sprite crop escaped input directory: {relative}")
    return path


def load_and_verify_sprite(root: Path, row: dict[str, Any]) -> tuple[np.ndarray, dict[str, Any]]:
    group = row.get("group")
    if group not in GROUPS or row.get("status") != "EXPORTED":
        raise ValueError("manifest contains an unexpected group or non-exported entry")
    suffix = row.get("suffix")
    if not isinstance(suffix, int) or isinstance(suffix, bool) or not 1 <= suffix <= GROUPS[group]["count"]:
        raise ValueError(f"invalid {group} Sprite suffix: {suffix!r}")
    relative = row.get("relative_path")
    if not isinstance(relative, str):
        raise ValueError(f"{group}#{suffix}: missing relative_path")
    path = safe_source(root, relative)
    raw_png = path.read_bytes()
    if len(raw_png) != row.get("png_bytes") or sha256_bytes(raw_png) != row.get("png_sha256"):
        raise ValueError(f"{group}#{suffix}: PNG size/SHA-256 mismatch")
    with Image.open(path) as source:
        if source.format != "PNG":
            raise ValueError(f"{group}#{suffix}: source crop is not PNG")
        rgba_image = source.convert("RGBA")
        rgba = np.asarray(rgba_image, dtype=np.uint8).copy()
    height, width = rgba.shape[:2]
    rgba_bytes = rgba.tobytes()
    if width != row.get("width") or height != row.get("height"):
        raise ValueError(f"{group}#{suffix}: PNG dimensions differ from Sprite manifest")
    if len(rgba_bytes) != row.get("rgba_bytes") or sha256_bytes(rgba_bytes) != row.get("rgba_sha256"):
        raise ValueError(f"{group}#{suffix}: decoded RGBA size/SHA-256 mismatch")
    if width != 64 or height <= 0 or height + 2 * GUTTER > PAGE_SIZE:
        raise ValueError(f"{group}#{suffix}: unsupported crop dimensions {width}x{height}")
    return rgba, {
        "group": group,
        "suffix": suffix,
        "sprite_name": row.get("sprite_name"),
        "path_id": row.get("path_id"),
        "width": width,
        "height": height,
        "relative_path": relative,
        "png_sha256": row["png_sha256"],
        "rgba_sha256": row["rgba_sha256"],
        "pivot": row.get("pivot"),
        "offset": row.get("offset"),
        "rect": row.get("rect"),
        "texture_rect": row.get("texture_rect"),
        "texture_rect_offset": row.get("texture_rect_offset"),
        "atlas_rect_offset": row.get("atlas_rect_offset"),
        "uv_transform": row.get("uv_transform"),
        "texture_name": row.get("texture_name"),
        "global_id_candidate": GROUPS[group]["global_base"] + suffix - 1,
        "mapping_status": "INDEX_CANDIDATE_NOT_PROVEN",
    }


def validate_manifest_rows(manifest: Any) -> list[dict[str, Any]]:
    """Select three complete candidate groups from either three- or six-group audit."""
    if not isinstance(manifest, list):
        raise ValueError("Sprite export manifest must be a JSON array")
    expected_selected = sum(spec["count"] for spec in GROUPS.values())
    if len(manifest) not in (expected_selected, 3475):
        raise ValueError(
            f"Sprite export manifest record count {len(manifest)} not in "
            f"({expected_selected}, 3475)"
        )

    expected_extra_counts = {"tile_sea8": 1159, "tile_cliffs": 65, "tile_land3": 195}

    grouped: dict[str, dict[int, dict[str, Any]]] = {
        name: {} for name in (*GROUPS.keys(), *EXTRA_AUDIT_GROUPS)
    }
    for index, row in enumerate(manifest):
        if not isinstance(row, dict):
            raise ValueError(f"Sprite export manifest row {index} is not an object")
        group = row.get("group")
        if group not in grouped:
            raise ValueError(f"unapproved Sprite group in manifest row {index}: {group!r}")
        if row.get("status") != "EXPORTED":
            raise ValueError(f"{group} manifest row {index} is not EXPORTED")
        suffix = row.get("suffix")
        if type(suffix) is not int:
            raise ValueError(f"{group} manifest row {index} has a non-integer suffix")
        # The three promoted core groups have dense 1..N suffixes. The
        # extra DE audit groups preserve native Sprite suffix IDs, which are
        # sparse/non-isomorphic to HD GM1 counts and must not be range-clamped.
        if suffix < 1 or (
            group in GROUPS and suffix > GROUPS[group]["count"]
        ):
            raise ValueError(f"{group} manifest row {index} has an out of range suffix")
        if suffix in grouped[group]:
            raise ValueError(f"duplicate Sprite manifest key: {group}#{suffix}")
        grouped[group][suffix] = row
    extra_present = any(grouped[name] for name in EXTRA_AUDIT_GROUPS)
    if extra_present:
        if sum(len(grouped[name]) for name in EXTRA_AUDIT_GROUPS) != sum(expected_extra_counts.values()):
            raise ValueError("six-group DE audit has incomplete extra Sprite groups")
        for group, expected_count in expected_extra_counts.items():
            if len(grouped[group]) != expected_count:
                raise ValueError(
                    f"{group}: full-audit record count {len(grouped[group])} != {expected_count}"
                )

    ordered: list[dict[str, Any]] = []
    for group, spec in GROUPS.items():
        expected = list(range(1, spec["count"] + 1))
        actual = sorted(grouped[group])
        if actual != expected:
            missing = sorted(set(expected) - set(actual))[:12]
            extra = sorted(set(actual) - set(expected))[:12]
            raise ValueError(
                f"{group}: expected exact suffixes 1..{spec['count']}; "
                f"missing={missing} extra={extra}"
            )
        ordered.extend(grouped[group][suffix] for suffix in expected)
    return ordered

def extrude_gutter(image: np.ndarray) -> np.ndarray:
    return np.pad(image, ((GUTTER, GUTTER), (GUTTER, GUTTER), (0, 0)), mode="edge")


def encode_shbe(rgba: bytes, width: int, height: int) -> bytes:
    pixels = width * height
    if width != PAGE_SIZE or height != PAGE_SIZE or len(rgba) != pixels * 4:
        raise ValueError("SHBE candidate pages must be 1024x1024 RGBA8")
    payload = SHBE_PREFIX.pack(width, height) + rgba
    header = SHBE_HEADER.pack(
        SHBE_MAGIC, SHBE_VERSION, SHBE_KIND_RGBA8,
        pixels, zlib.crc32(payload) & 0xFFFFFFFF,
    )
    encoded = header + payload
    if len(encoded) > 8 * 1024 * 1024:
        raise ValueError("SHBE page exceeds the runtime 8 MiB file-read limit")
    return encoded


def build_pages(items: list[tuple[np.ndarray, dict[str, Any]]]) -> tuple[list[bytes], list[dict[str, Any]]]:
    """Deterministic 15-column shelf pack, sorted by descending decoded image height."""
    normalized: list[tuple[np.ndarray, dict[str, Any], int, int]] = []
    for rgba, metadata in items:
        if not isinstance(rgba, np.ndarray) or rgba.ndim != 3 or rgba.shape[2] != 4:
            raise ValueError("Sprite page input must be an HxWx4 RGBA image")
        height, width = (int(rgba.shape[0]), int(rgba.shape[1]))
        if width <= 0 or height <= 0:
            raise ValueError("Sprite page input has empty dimensions")
        if "width" in metadata and metadata["width"] != width:
            raise ValueError("Sprite metadata width differs from decoded RGBA image")
        if "height" in metadata and metadata["height"] != height:
            raise ValueError("Sprite metadata height differs from decoded RGBA image")
        normalized.append((rgba, metadata, height, width))

    ordered = sorted(
        normalized,
        key=lambda item: (
            -item[2],
            GROUP_ORDER[item[1]["group"]],
            int(item[1]["suffix"]),
        ),
    )
    page_pixels = bytearray(PAGE_SIZE * PAGE_SIZE * 4)
    page_number = 0
    x = 0
    y = 0
    row_height = 0
    column = 0
    placements: list[dict[str, Any]] = []
    pages: list[bytes] = []
    row_items: list[tuple[np.ndarray, dict[str, Any]]] = []

    def flush_row() -> None:
        nonlocal x, y, row_height, column, row_items
        if not row_items:
            return
        y += row_height + 2 * GUTTER
        x = 0
        row_height = 0
        column = 0
        row_items = []

    def flush_page() -> None:
        nonlocal page_pixels, page_number, x, y, row_height, column, row_items
        flush_row()
        if page_number < 0:
            return
        pages.append(bytes(page_pixels))
        page_number += 1
        page_pixels = bytearray(PAGE_SIZE * PAGE_SIZE * 4)
        x = 0
        y = 0
        row_height = 0
        column = 0
        row_items = []

    page_number = 0
    for rgba, metadata, image_height, image_width in ordered:
        padded = extrude_gutter(rgba)
        padded_height, padded_width = padded.shape[:2]
        if padded_width > PAGE_SIZE:
            raise ValueError("Sprite plus gutter is wider than SHBE page")
        if column >= 15 or x + padded_width > PAGE_SIZE:
            flush_row()
        if y + padded_height > PAGE_SIZE:
            flush_page()
        slot_x, slot_y = x, y
        padded_bytes = padded.tobytes()
        for line in range(padded_height):
            src_start = line * padded_width * 4
            dst_start = ((slot_y + line) * PAGE_SIZE + slot_x) * 4
            page_pixels[dst_start:dst_start + padded_width * 4] = padded_bytes[
                src_start:src_start + padded_width * 4
            ]
        placements.append({
            **metadata,
            "page_index": page_number,
            "x": slot_x + GUTTER,
            "y": slot_y + GUTTER,
            "width": image_width,
            "height": image_height,
            "gutter": GUTTER,
            "u0": (slot_x + GUTTER + 0.5) / PAGE_SIZE,
            "v0": (slot_y + GUTTER + 0.5) / PAGE_SIZE,
            "u1": (slot_x + GUTTER + image_width - 0.5) / PAGE_SIZE,
            "v1": (slot_y + GUTTER + image_height - 0.5) / PAGE_SIZE,
        })
        row_items.append((rgba, metadata))
        x += padded_width
        row_height = max(row_height, padded_height)
        column += 1
    flush_page()
    if len(pages) > MAX_PAGES:
        raise ValueError(f"candidate atlas requires {len(pages)} pages; maximum is {MAX_PAGES}")
    return pages, placements


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sprite-root", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--resources-assets-sha256", required=True)
    parser.add_argument("--resources-sidecar-sha256", required=True)
    parser.add_argument("--sprite-manifest-sha256", default=None)
    args = parser.parse_args()
    for label, digest in (
        ("resources.assets", args.resources_assets_sha256),
        ("resources.assets.resS", args.resources_sidecar_sha256),
    ):
        if not PNG_SHA_RE.fullmatch(digest):
            raise SystemExit(f"{label} SHA-256 is invalid")
    root = args.sprite_root.resolve(strict=True)
    manifest_path = (root / "sprite-export-manifest.json").resolve(strict=True)
    if not manifest_path.is_relative_to(root):
        raise SystemExit("sprite manifest must be inside sprite root")
    manifest_bytes = manifest_path.read_bytes()
    manifest_sha = sha256_bytes(manifest_bytes)
    if args.sprite_manifest_sha256 and manifest_sha != args.sprite_manifest_sha256:
        raise SystemExit("Sprite export manifest SHA-256 mismatch")
    manifest = json.loads(manifest_bytes.decode("utf-8"))
    try:
        rows = validate_manifest_rows(manifest)
    except ValueError as exc:
        raise SystemExit(f"DE_SPRITE_MANIFEST_REJECTED: {exc}") from exc

    loaded: list[tuple[np.ndarray, dict[str, Any]]] = []
    for row in rows:
        loaded.append(load_and_verify_sprite(root, row))
    pages, placements = build_pages(loaded)

    output = args.output_dir.resolve()
    output.mkdir(parents=True, exist_ok=True)
    page_records = []
    for index, rgba in enumerate(pages):
        name = f"de-gm1-atlas-{index:03d}.shbe"
        encoded = encode_shbe(rgba, PAGE_SIZE, PAGE_SIZE)
        target = output / name
        target.write_bytes(encoded)
        page_records.append({
            "file": name,
            "width": PAGE_SIZE,
            "height": PAGE_SIZE,
            "rgba_bytes": len(rgba),
            "bytes": len(encoded),
            "sha256": sha256_bytes(encoded),
            "crc32_payload": f"{zlib.crc32(encoded[16:]) & 0xFFFFFFFF:08x}",
        })

    placements.sort(key=lambda row: (GROUP_ORDER[row["group"]], row["suffix"]))
    report = {
        "schema": "stronghold_de_sprite_gm1_candidate_atlas_v1",
        "source": {
            "unity_resources_assets_sha256": args.resources_assets_sha256,
            "unity_resources_assets_resS_sha256": args.resources_sidecar_sha256,
            "sprite_export_manifest_sha256": manifest_sha,
            "sprite_count": len(placements),
        },
        "format": {
            "container": "SHBE",
            "version": 1,
            "kind": "RGBA8",
            "page_dimensions": [PAGE_SIZE, PAGE_SIZE],
            "gutter_pixels": GUTTER,
            "maximum_page_file_bytes": 8 * 1024 * 1024,
            "resident_rgba_bytes_all_pages": len(pages) * PAGE_SIZE * PAGE_SIZE * 4,
        },
        "candidate_groups": {
            name: {
                **spec,
                "mapping_formula": f"{spec['global_base']} + (Sprite suffix - 1)",
                "status": "INDEX_CANDIDATE_NOT_PROVEN",
            }
            for name, spec in GROUPS.items()
        },
        "pages": page_records,
        "placements": placements,
        "runtime_promoted": False,
        "release_promoted": False,
        "acceptance": (
            "Offline SHBE bake only. Sprite suffix/global GM1 ID associations are candidates; "
            "no runtime crosswalk, gameplay rendering, or Xenos performance is accepted."
        ),
    }
    (output / "DE_GM1_CANDIDATE_ATLAS_MANIFEST.json").write_text(
        json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
    )
    print(json.dumps({
        "status": "SHBE_CANDIDATE_BAKE_PASS",
        "sprites": len(placements),
        "pages": len(pages),
        "rgba_resident_bytes": len(pages) * PAGE_SIZE * PAGE_SIZE * 4,
        "runtime_promoted": False,
    }, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
