#!/usr/bin/env python3
"""Choose a verified hybrid Stronghold 1 + Definitive Edition visual asset set.

Large ED artwork may replace like-for-like splash/victory/credits illustrations.
Original GM1/TGX gameplay art, frontend panels, fonts, icons and controls stay
from Stronghold 1. ED-only campaign/siege backdrops are reported separately and
never silently substituted into an unrelated original screen.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path, PurePosixPath
from typing import Any

HASH_LINE = re.compile(r"^([0-9a-f]{64})[ \t]+\*?(.+)$")
MIN_HD_WIDTH = 1280
MIN_HD_HEIGHT = 720
MIN_IMPROVEMENT_RATIO = 1.5

@dataclass(frozen=True)
class VisualPair:
    role: str
    original: str
    enhanced: str
    output: str
    reason: str

PAIRED_VISUALS = (
    VisualPair("startup_splash",
        "Stronghold - MAP + GM1/gfx/startup screen.tgx",
        "MAP + GM1 + TGX ED/Assets/GUI/Images/Splash.png",
        "startup-screen-hd.shbe",
        "4K ED splash replaces only the full-screen startup illustration; 4:3 source remains the safe fallback."),
    VisualPair("victory_banquet",
        "Stronghold - MAP + GM1/gfx/victory_banquet.tgx",
        "MAP + GM1 + TGX ED/Assets/GUI/Images/victory_banquet.png",
        "victory-banquet-hd.shbe",
        "Same named victory illustration at higher native resolution."),
    VisualPair("victory_military_small",
        "Stronghold - MAP + GM1/gfx/victory_military_small.tgx",
        "MAP + GM1 + TGX ED/Assets/GUI/Images/victory_military_small.png",
        "victory-military-small-hd.shbe",
        "Same named victory illustration at higher native resolution."),
    VisualPair("credits_01",
        "Stronghold - MAP + GM1/gfx/credits_1.tgx",
        "MAP + GM1 + TGX ED/Assets/GUI/Images/credits1.png",
        "credits-01-hd.shbe",
        "Matching first credits illustration with substantially more source pixels."),
    VisualPair("credits_02",
        "Stronghold - MAP + GM1/gfx/credits_2.tgx",
        "MAP + GM1 + TGX ED/Assets/GUI/Images/credits2.png",
        "credits-02-hd.shbe",
        "Matching second credits illustration with substantially more source pixels."),
    VisualPair("credits_03",
        "Stronghold - MAP + GM1/gfx/credits_3.tgx",
        "MAP + GM1 + TGX ED/Assets/GUI/Images/credits3.png",
        "credits-03-hd.shbe",
        "Matching third credits illustration with substantially more source pixels."),
    VisualPair("credits_04",
        "Stronghold - MAP + GM1/gfx/credits_4.tgx",
        "MAP + GM1 + TGX ED/Assets/GUI/Images/credits4.png",
        "credits-04-hd.shbe",
        "Matching fourth credits illustration with substantially more source pixels."),
)

# No same-screen original counterpart was verified; keep these separate.
ED_ONLY_VISUALS = (
    ("campaign_map", "MAP + GM1 + TGX ED/Assets/GUI/Images/CampaignMap.png", "campaign-map-hd.shbe"),
    ("siege_trail_map", "MAP + GM1 + TGX ED/Assets/GUI/Images/SiegeTrailMap.png", "siege-trail-map-hd.shbe"),
    ("siege_trail_map_2", "MAP + GM1 + TGX ED/Assets/GUI/Images/SiegeTrailMap2.png", "siege-trail-map-2-hd.shbe"),
)

# Preserve these original Stronghold 1 assets exactly: no ED replacement.
ORIGINAL_KEEP = (
    ("main_frontend", "Stronghold - MAP + GM1/gfx/frontend_main.tgx"),
    ("main_frontend_alt", "Stronghold - MAP + GM1/gfx/frontend_main2.tgx"),
    ("builder_frontend", "Stronghold - MAP + GM1/gfx/frontend_builder.tgx"),
    ("builder_frontend_alt", "Stronghold - MAP + GM1/gfx/frontend_builder2.tgx"),
    ("economics_frontend", "Stronghold - MAP + GM1/gfx/frontend_economics.tgx"),
    ("economics_frontend_alt", "Stronghold - MAP + GM1/gfx/frontend_economics2.tgx"),
    ("combat_frontend", "Stronghold - MAP + GM1/gfx/frontend_combat.tgx"),
    ("combat_frontend_alt", "Stronghold - MAP + GM1/gfx/frontend_combat2.tgx"),
    ("map_editor_frontend", "Stronghold - MAP + GM1/gfx/frontend_mapeditor.tgx"),
    ("briefing_background", "Stronghold - MAP + GM1/gfx/briefing_screen_background.tgx"),
    ("original_logo", "Stronghold - MAP + GM1/gfx/logo1.tgx"),
    ("original_stronghold_logo", "Stronghold - MAP + GM1/gfx/stronghold_logo.tgx"),
    ("original_tile_atlas", "Stronghold - MAP + GM1/gm/tile_land8.gm1"),
)

ORIGINAL_HD_BACKDROPS = (
    ("sh1_original_high_resolution_background",
     "Stronghold - MAP + GM1/gfx/SH1_Back.tgx",
     "sh1-background-720p.shbe"),
)



def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def safe_source_path(root: Path, relative: str) -> Path:
    item = PurePosixPath(relative)
    if item.is_absolute() or not item.parts or any(part in ("", ".", "..") for part in item.parts):
        raise ValueError(f"unsafe source path: {relative}")
    path = (root / Path(*item.parts)).resolve(strict=True)
    if not path.is_relative_to(root) or not path.is_file():
        raise ValueError(f"source is outside source root or not a file: {relative}")
    return path


def read_manifest(root: Path, manifest: Path, expected_sha: str) -> tuple[dict[str, str], str]:
    if not re.fullmatch(r"[0-9a-f]{64}", expected_sha):
        raise ValueError("--manifest-sha256 must be 64 lowercase hexadecimal characters")
    manifest = manifest.resolve(strict=True)
    if not manifest.is_relative_to(root):
        raise ValueError("SHA256SUMS.txt must be inside --source-root")
    raw = manifest.read_bytes()
    actual = hashlib.sha256(raw).hexdigest()
    if actual != expected_sha:
        raise ValueError("SHA256SUMS.txt manifest digest mismatch")
    result: dict[str, str] = {}
    for number, line in enumerate(raw.decode("utf-8").splitlines(), 1):
        if not line.strip():
            continue
        match = HASH_LINE.fullmatch(line)
        if not match:
            raise ValueError(f"malformed SHA256SUMS.txt line {number}")
        digest, relative = match.groups()
        if relative in result:
            raise ValueError(f"duplicate path in SHA256SUMS.txt: {relative}")
        result[relative] = digest
    return result, actual


def dimensions(path: Path, relative: str) -> tuple[int, int] | None:
    with path.open("rb") as stream:
        head = stream.read(32)
        suffix = PurePosixPath(relative).suffix.lower()
        if suffix == ".tgx" and len(head) >= 8:
            width = int.from_bytes(head[0:4], "little")
            height = int.from_bytes(head[4:8], "little")
            if 0 < width <= 8192 and 0 < height <= 8192:
                return width, height
        if head[:4] == bytes((137, 80, 78, 71)) and len(head) >= 24:
            width, height = int.from_bytes(head[16:20], "big"), int.from_bytes(head[20:24], "big")
            if width and height:
                return width, height
        if head[:3] == b"GIF" and len(head) >= 10:
            width, height = int.from_bytes(head[6:8], "little"), int.from_bytes(head[8:10], "little")
            if width and height:
                return width, height
        if head[:2] == b"BM" and len(head) >= 26:
            width = abs(int.from_bytes(head[18:22], "little", signed=True))
            height = abs(int.from_bytes(head[22:26], "little", signed=True))
            if width and height:
                return width, height
        if head[:4] == b"DDS " and len(head) >= 20:
            width, height = int.from_bytes(head[16:20], "little"), int.from_bytes(head[12:16], "little")
            if width and height:
                return width, height
    return None


def verified_asset(root: Path, manifest: dict[str, str], relative: str) -> dict[str, Any]:
    expected = manifest.get(relative)
    if expected is None:
        raise ValueError(f"source asset is not listed in SHA256SUMS.txt: {relative}")
    path = safe_source_path(root, relative)
    actual = sha256_file(path)
    if actual != expected:
        raise ValueError(f"source SHA-256 mismatch: {relative}")
    image_size = dimensions(path, relative)
    width, height = image_size if image_size is not None else (None, None)
    pixels = width * height if width is not None and height is not None else None
    return {"path": relative, "bytes": path.stat().st_size, "sha256": actual,
            "width": width, "height": height, "pixels": pixels}


def run_bake(root: Path, manifest: Path, manifest_sha: str, relative: str,
             output_dir: Path, output_name: str) -> dict[str, Any]:
    script = Path(__file__).with_name("video_frame_to_shbe.py")
    output = output_dir / output_name
    command = [
        sys.executable, str(script), "--source-root", str(root),
        "--manifest", str(manifest), "--manifest-sha256", manifest_sha,
        "--source-image", relative, "--timestamp", "0", "--output", str(output),
    ]
    result = subprocess.run(command, check=False, capture_output=True, text=True)
    if result.returncode != 0:
        raise ValueError(f"HD artwork bake failed for {relative}: {result.stdout}{result.stderr}")
    return {"output": str(output), "stdout": result.stdout.strip()}


def run_tgx_bake(
    root: Path, manifest: Path, manifest_sha: str, relative: str,
    reference_dir: Path, output_dir: Path, output_name: str,
    converter: Path, baker_script: Path,
) -> dict[str, Any]:
    output = output_dir / output_name
    command = [
        sys.executable, str(converter), "--kind", "tgx",
        "--source-root", str(root), "--manifest", str(manifest),
        "--manifest-sha256", manifest_sha, "--source-asset", relative,
        "--reference-output", str(reference_dir), "--output-dir", str(output_dir),
        "--output-name", output_name, "--target-width", "1280", "--target-height", "720",
        "--baker-script", str(baker_script),
    ]
    result = subprocess.run(command, check=False, capture_output=True, text=True)
    if result.returncode != 0:
        raise ValueError(
            f"Original TGX background bake failed for {relative}: {result.stdout}{result.stderr}"
        )
    return {"output": str(output), "stdout": result.stdout.strip()}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--manifest-sha256", required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--bake", action="store_true", help="create selected SHBE images in --bake-dir")
    parser.add_argument("--bake-dir", type=Path, help="deployment data/bake directory")
    parser.add_argument("--bake-optional-ed", action="store_true",
                        help="also bake ED-only maps as separate, not-yet-wired assets")
    parser.add_argument("--tgx-reference-dir", type=Path,
                        help="pinned MIT exporter output for the original SH1_Back.tgx")
    parser.add_argument("--tgx-converter", type=Path,
                        default=Path(__file__).with_name("gm1_tgx_reference_to_shbe.py"))
    parser.add_argument("--shbe-baker", type=Path,
                        default=Path(__file__).with_name("rgba8_image_shbe.py"))
    args = parser.parse_args()

    try:
        root = args.source_root.resolve(strict=True)
        manifest_path = args.manifest.resolve(strict=True)
        manifest, manifest_sha = read_manifest(root, manifest_path, args.manifest_sha256)
        if args.bake and args.bake_dir is None:
            raise ValueError("--bake requires --bake-dir")
        if args.bake_optional_ed and not args.bake:
            raise ValueError("--bake-optional-ed requires --bake")
        tgx_reference_dir = None
        tgx_converter = args.tgx_converter.resolve(strict=True)
        shbe_baker = args.shbe_baker.resolve(strict=True)
        if args.bake:
            if args.tgx_reference_dir is None:
                raise ValueError("--bake requires --tgx-reference-dir with the pinned TGX reference export")
            tgx_reference_dir = args.tgx_reference_dir.resolve(strict=True)

        pairs: list[dict[str, Any]] = []
        bake_jobs: list[tuple[str, str]] = []
        for spec in PAIRED_VISUALS:
            original = verified_asset(root, manifest, spec.original)
            enhanced = verified_asset(root, manifest, spec.enhanced)
            ratio = enhanced["pixels"] / max(1, original["pixels"])
            qualifies = (enhanced["width"] >= MIN_HD_WIDTH and enhanced["height"] >= MIN_HD_HEIGHT
                         and ratio >= MIN_IMPROVEMENT_RATIO)
            selected = enhanced if qualifies else original
            pairs.append({
                "role": spec.role, "original": original, "enhanced": enhanced,
                "selected": "definitive_edition_hd" if qualifies else "original_stronghold_1_fallback",
                "selected_asset": selected, "output": spec.output if qualifies else None,
                "pixel_count_improvement": round(ratio, 3),
                "reason": spec.reason if qualifies else
                    "ED source did not meet the minimum HD/improvement threshold; preserve original.",
            })
            if qualifies:
                bake_jobs.append((spec.enhanced, spec.output))

        kept: list[dict[str, Any]] = []
        for role, relative in ORIGINAL_KEEP:
            kept.append({"role": role, "asset": verified_asset(root, manifest, relative),
                         "decision": "keep_original_sh1",
                         "reason": "gameplay/UI element; no cross-edition replacement"})

        original_hd_backdrops: list[dict[str, Any]] = []
        tgx_bake_jobs: list[tuple[str, str]] = []
        for role, relative, output_name in ORIGINAL_HD_BACKDROPS:
            asset = verified_asset(root, manifest, relative)
            qualifies = (
                asset["width"] is not None and asset["height"] is not None
                and asset["width"] >= MIN_HD_WIDTH and asset["height"] >= MIN_HD_HEIGHT
            )
            if not qualifies:
                raise ValueError(f"original HD background failed minimum resolution: {relative}")
            original_hd_backdrops.append({
                "role": role, "asset": asset, "decision": "prefer_original_sh1",
                "output": output_name,
                "reason": "Original Stronghold 1 background has verified native HD pixels; prefer it over cross-edition substitutions.",
            })
            if args.bake:
                tgx_bake_jobs.append((relative, output_name))

        optional: list[dict[str, Any]] = []
        for role, relative, output_name in ED_ONLY_VISUALS:
            asset = verified_asset(root, manifest, relative)
            hd = asset["width"] >= MIN_HD_WIDTH and asset["height"] >= MIN_HD_HEIGHT
            optional.append({
                "role": role, "asset": asset, "hd_qualified": hd,
                "output": output_name if hd else None,
                "decision": "separate_ed_only_visual" if hd else "do_not_use",
                "reason": "No exact same-screen original asset was proven; keep separate until the corresponding screen is implemented.",
            })
            if hd and args.bake_optional_ed:
                bake_jobs.append((relative, output_name))

        report: dict[str, Any] = {
            "schema": 1,
            "policy": {
                "target": "Xbox 360 FreeBoot/RGH/JTAG, 1280x720 HD presentation",
                "only_hd_backgrounds_splash_victory_credits_may_use_ed": True,
                "original_frontend_ui_fonts_icons_buttons_and_tile_gm1_are_preserved": True,
                "minimum_hd_source": [MIN_HD_WIDTH, MIN_HD_HEIGHT],
                "minimum_pixel_improvement_ratio": MIN_IMPROVEMENT_RATIO,
                "downscale": "Lanczos; preserve aspect ratio; letterbox rather than crop or upscale",
                "source_manifest_sha256": manifest_sha,
            },
            "paired_visual_replacements": pairs,
            "original_sh1_hd_backdrops": original_hd_backdrops,
            "original_sh1_assets_preserved": kept,
            "ed_only_hd_screens_not_substituted": optional,
            "baked_assets": [],
        }

        if args.bake:
            args.bake_dir.mkdir(parents=True, exist_ok=True)
            for relative, output_name in tgx_bake_jobs:
                report["baked_assets"].append({
                    "source": relative,
                    **run_tgx_bake(root, manifest_path, manifest_sha, relative,
                                   tgx_reference_dir, args.bake_dir, output_name,
                                   tgx_converter, shbe_baker),
                })
            for relative, output_name in bake_jobs:
                report["baked_assets"].append({
                    "source": relative,
                    **run_bake(root, manifest_path, manifest_sha, relative, args.bake_dir, output_name),
                })

        output_path = args.output.resolve()
        output_path.parent.mkdir(parents=True, exist_ok=True)
        output_path.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    except (OSError, UnicodeDecodeError, ValueError, json.JSONDecodeError) as error:
        print(f"HYBRID_VISUAL_SELECTION_FAIL: {error}", file=sys.stderr)
        return 1

    enhanced_count = sum(item["selected"] == "definitive_edition_hd"
                         for item in report["paired_visual_replacements"])
    preserved_count = len(report["original_sh1_assets_preserved"])
    original_hd_count = len(report["original_sh1_hd_backdrops"])
    ed_only_count = sum(item["hd_qualified"]
                        for item in report["ed_only_hd_screens_not_substituted"])
    print(f"HYBRID_VISUAL_SELECTION_PASS enhanced_pairs={enhanced_count} "
          f"original_hd_backdrops={original_hd_count} original_assets_preserved={preserved_count} "
          f"ed_only_hd_options={ed_only_count} baked={len(report['baked_assets'])} report={output_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
