#!/usr/bin/env python3
"""Convert pinned MIT GM1/TGX reference exports to SHA-256-provenance SHBE v1."""
from __future__ import annotations
import argparse, csv, hashlib, json, re, struct, subprocess, sys, tempfile
from pathlib import Path, PurePosixPath

REPO = "https://github.com/PodeCaradox/Gm1KonverterCrossPlatform"
REV = "8402c8ddd232739052ef1de059a031a7b59fdc90"
LICENSE = "MIT"
PAGE_W, PAGE_H = 2048, 1022
MAX_ATLAS_PAGES = 16
HASH_RE = re.compile(r"^([0-9a-f]{64})[ \t]+\*?(.+)$")
GM1_COLUMNS = ["group","first_image","part_count","width","height","tile_offset_y","raw_argb1555_bytes","sha256"]


def verified_source(root: Path, manifest_file: Path, manifest_sha: str, relative: str):
    if not re.fullmatch(r"[0-9a-f]{64}", manifest_sha):
        raise ValueError("invalid expected manifest SHA-256")
    rel = PurePosixPath(relative)
    if rel.is_absolute() or not rel.parts or any(x in ("", ".", "..") for x in rel.parts):
        raise ValueError("source asset path must be relative and traversal-free")
    asset = (root / Path(*rel.parts)).resolve(strict=True)
    if not asset.is_relative_to(root.resolve()) or not asset.is_file():
        raise ValueError("source asset escaped the private source root")
    manifest = manifest_file.resolve(strict=True)
    if not manifest.is_relative_to(root.resolve()):
        raise ValueError("SHA256SUMS.txt must be inside private source root")
    raw = manifest.read_bytes()
    actual_manifest = hashlib.sha256(raw).hexdigest()
    if actual_manifest != manifest_sha:
        raise ValueError("source SHA256SUMS.txt digest mismatch")
    expected = None
    seen = set()
    for number, line in enumerate(raw.decode("utf-8").splitlines(), 1):
        m = HASH_RE.fullmatch(line)
        if not m:
            raise ValueError(f"malformed SHA256SUMS.txt line {number}")
        digest, path = m.groups()
        if path in seen:
            raise ValueError(f"duplicate SHA256SUMS.txt path: {path}")
        seen.add(path)
        if path == relative:
            expected = digest
    if expected is None:
        raise ValueError("original asset is absent from SHA256SUMS.txt")
    actual_asset = hashlib.sha256(asset.read_bytes()).hexdigest()
    if actual_asset != expected:
        raise ValueError("original asset SHA-256 mismatch; refusing conversion")
    return asset, actual_asset, actual_manifest


def reference_metadata(export_dir: Path, source_sha: str, source_bytes: int):
    values = {}
    for number, line in enumerate((export_dir / "source.txt").read_text(encoding="utf-8").splitlines(), 1):
        if "=" not in line:
            raise ValueError(f"malformed reference source.txt line {number}")
        key, value = line.split("=", 1)
        if not key or key in values:
            raise ValueError(f"duplicate or empty reference metadata key: {key}")
        values[key] = value
    expected = {
        "reference_repository": REPO, "reference_revision": REV,
        "reference_license": LICENSE, "source_sha256": source_sha,
        "source_bytes": str(source_bytes),
    }
    for key, value in expected.items():
        if values.get(key) != value:
            raise ValueError(f"reference export {key} mismatch")
    return values


def argb1555_to_rgba(raw: bytes, width: int, height: int) -> bytes:
    if width <= 0 or height <= 0 or width > 8192 or height > 8192:
        raise ValueError("reference image dimensions are invalid")
    pixels = width * height
    if pixels > 0xFFFFFFFF or len(raw) != pixels * 2:
        raise ValueError("ARGB1555 bytes do not match dimensions")
    rgba = bytearray(pixels * 4)
    for i in range(pixels):
        p = struct.unpack_from("<H", raw, i * 2)[0]
        r, g, b = (p >> 10) & 31, (p >> 5) & 31, p & 31
        rgba[i*4:i*4+4] = bytes(((r<<3)|(r>>2), (g<<3)|(g>>2), (b<<3)|(b>>2), 255 if p&0x8000 else 0))
    return bytes(rgba)


def resize_letterbox_rgba(
    rgba: bytes, source_width: int, source_height: int,
    target_width: int, target_height: int,
) -> tuple[bytes, dict[str, object]]:
    if target_width <= 0 or target_height <= 0 or target_width > 8192 or target_height > 8192:
        raise ValueError("target dimensions are outside the safe SHBE range")
    if source_width <= 0 or source_height <= 0 or len(rgba) != source_width * source_height * 4:
        raise ValueError("source RGBA dimensions/byte count mismatch")
    try:
        from PIL import Image
    except ImportError as exc:
        raise ValueError("Pillow is required for offline Lanczos TGX resize") from exc

    # Never enlarge source pixels. Preserve the complete image and center it in
    # an opaque 0x101820 canvas; a 1920x1200 SH1_Back becomes 1152x720 + 64px
    # pillarbox on each side when the target is 1280x720.
    scale = min(target_width / source_width, target_height / source_height, 1.0)
    scaled_width = max(1, min(target_width, int(source_width * scale + 0.5)))
    scaled_height = max(1, min(target_height, int(source_height * scale + 0.5)))
    with Image.frombytes("RGBA", (source_width, source_height), rgba) as source:
        resized = source.resize(
            (scaled_width, scaled_height),
            resample=Image.Resampling.LANCZOS,
        )
        canvas = Image.new("RGBA", (target_width, target_height), (16, 24, 32, 255))
        left = (target_width - scaled_width) // 2
        top = (target_height - scaled_height) // 2
        canvas.alpha_composite(resized, (left, top))
        output = canvas.tobytes()
    return output, {
        "operation": "lanczos-downscale-letterbox",
        "source_dimensions": [source_width, source_height],
        "target_dimensions": [target_width, target_height],
        "scaled_dimensions": [scaled_width, scaled_height],
        "offset": [left, top],
        "background_rgba": [16, 24, 32, 255],
        "upscale": False,
        "crop": False,
    }


def write_shbe(args, source_sha: str, manifest_sha: str, output: Path,
               rgba: bytes, width: int, height: int, decoder: str,
               source_dimensions: tuple[int, int] | None = None,
               processing: dict[str, object] | None = None):
    with tempfile.TemporaryDirectory(prefix="stronghold-shbe-") as td:
        temp = Path(td)
        rgba_file, report_file = temp / "decoded.rgba", temp / "decode-report.json"
        rgba_file.write_bytes(rgba)
        report_file.write_text(json.dumps({
            "source_asset": args.source_asset,
            "source_asset_sha256": source_sha,
            "decoded_rgba_sha256": hashlib.sha256(rgba).hexdigest(),
            "decoder": decoder, "decoder_commit": REV, "decoder_license": LICENSE,
            "width": width, "height": height,
            "source_dimensions": list(source_dimensions or (width, height)),
            "processing": processing or {"operation": "none", "source_dimensions": [width, height]},
        }, sort_keys=True), encoding="utf-8")
        command = [
            sys.executable, str(args.baker_script),
            "--source-root", str(args.source_root), "--manifest", str(args.manifest),
            "--manifest-sha256", manifest_sha, "--source-asset", args.source_asset,
            "--rgba", str(rgba_file), "--decode-report", str(report_file),
            "--width", str(width), "--height", str(height), "--output", str(output),
        ]
        result = subprocess.run(command, capture_output=True, text=True, check=False)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)
    provenance = json.loads(output.with_name(output.name + ".provenance.json").read_text(encoding="utf-8"))
    if provenance.get("source_asset_sha256") != source_sha:
        raise ValueError("SHBE provenance lost original source SHA-256")
    return provenance


def bake_tgx(args, source_sha, manifest_sha, source_bytes, output_dir):
    meta = reference_metadata(args.reference_output, source_sha, source_bytes)
    width, height = int(meta["width"]), int(meta["height"])
    raw = (args.reference_output / "image.argb1555").read_bytes()
    if hashlib.sha256(raw).hexdigest() != meta.get("raw_argb1555_sha256"):
        raise ValueError("TGX reference pixels SHA-256 mismatch")
    rgba = argb1555_to_rgba(raw, width, height)
    source_dimensions = (width, height)
    processing = {"operation": "none", "source_dimensions": [width, height]}
    if args.target_width is not None or args.target_height is not None:
        if args.target_width is None or args.target_height is None:
            raise ValueError("--target-width and --target-height must be supplied together")
        rgba, processing = resize_letterbox_rgba(
            rgba, width, height, args.target_width, args.target_height)
        width, height = args.target_width, args.target_height
    name = args.output_name or (Path(args.source_asset).stem + ".shbe")
    if PurePosixPath(name).name != name or not name.endswith(".shbe"):
        raise ValueError("TGX output name must be a plain .shbe filename")
    output_dir.mkdir(parents=True, exist_ok=True)
    provenance = write_shbe(args, source_sha, manifest_sha, output_dir / name, rgba, width, height,
                            "Gm1KonverterCrossPlatform.Core.TgxCodec.Decode",
                            source_dimensions=source_dimensions, processing=processing)
    return {"kind":"TGX","source_asset":args.source_asset,"source_asset_sha256":source_sha,
            "source_manifest_sha256":manifest_sha,"reference_revision":REV,"reference_license":LICENSE,
            "source_dimensions":list(source_dimensions),"processing":processing,
            "outputs":[{"file":name,"width":width,"height":height,
                        "bytes":provenance["output_bytes"],"sha256":provenance["output_sha256"]}]}


def bake_gm1(args, source_sha, manifest_sha, source_bytes, output_dir):
    meta = reference_metadata(args.reference_output, source_sha, source_bytes)
    record_count, expected_groups = int(meta["type_tile_records"]), int(meta["rendered_groups"])
    if record_count != 512:
        raise ValueError("GM1 source is not the expected 512-record TYPE_TILE table")
    with (args.reference_output / "manifest.csv").open("r", encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames != GM1_COLUMNS:
            raise ValueError("GM1 reference group manifest schema mismatch")
        groups = list(reader)
    if not groups or len(groups) != expected_groups:
        raise ValueError("GM1 group count does not match source.txt")

    output_dir.mkdir(parents=True, exist_ok=True)
    pages, placements = [], []
    page = bytearray(PAGE_W * PAGE_H * 4)
    page_groups = []
    page_no = 0
    x = y = 1
    row_h = 0
    used_w = used_h = 1
    next_image = 0

    def flush():
        nonlocal page, page_groups, page_no, x, y, row_h, used_w, used_h
        if not page_groups:
            return
        if page_no >= MAX_ATLAS_PAGES:
            raise ValueError("GM1 atlas exceeds the runtime limit of 16 SHBE pages")
        cropped = bytearray(used_w * used_h * 4)
        for row in range(used_h):
            src, dst = row * PAGE_W * 4, row * used_w * 4
            cropped[dst:dst+used_w*4] = page[src:src+used_w*4]
        name = "tile_land8-atlas.shbe" if page_no == 0 else f"tile_land8-atlas-{page_no:03d}.shbe"
        prov = write_shbe(args, source_sha, manifest_sha, output_dir / name,
                          bytes(cropped), used_w, used_h,
                          "Gm1KonverterCrossPlatform.Core.TileObjectCodec.Render")
        pages.append({"file":name,"width":used_w,"height":used_h,
                      "bytes":prov["output_bytes"],"sha256":prov["output_sha256"],
                      "groups":page_groups.copy()})
        page_no += 1
        page = bytearray(PAGE_W * PAGE_H * 4)
        page_groups = []
        x = y = 1
        row_h = 0
        used_w = used_h = 1

    for expected_index, row in enumerate(groups):
        try:
            group_id = int(row["group"]); first = int(row["first_image"])
            parts = int(row["part_count"]); width = int(row["width"])
            height = int(row["height"]); raw_len = int(row["raw_argb1555_bytes"])
            offset_y = int(row["tile_offset_y"]); expected_raw_sha = row["sha256"]
        except (KeyError, TypeError, ValueError) as exc:
            raise ValueError(f"invalid GM1 group record {expected_index}") from exc
        if group_id != expected_index or first != next_image or parts <= 0:
            raise ValueError("GM1 groups must partition all source records in order")
        if not re.fullmatch(r"[0-9a-f]{64}", expected_raw_sha):
            raise ValueError(f"invalid rendered group SHA-256: {group_id}")
        raw = (args.reference_output / f"group_{group_id:04d}.argb1555").read_bytes()
        if len(raw) != raw_len or hashlib.sha256(raw).hexdigest() != expected_raw_sha:
            raise ValueError(f"rendered GM1 group hash/size mismatch: {group_id}")
        rgba = argb1555_to_rgba(raw, width, height)
        if width + 2 > PAGE_W or height + 2 > PAGE_H:
            raise ValueError(f"GM1 group exceeds SHBE page: {group_id}")
        if x + width + 1 > PAGE_W:
            x, y, row_h = 1, y + row_h + 1, 0
        if y + height + 1 > PAGE_H:
            flush()
        # Transparent one-pixel gutters keep adjacent rendered objects separate.
        for row_no in range(height):
            src, dst = row_no * width * 4, ((y + row_no) * PAGE_W + x) * 4
            page[dst:dst+width*4] = rgba[src:src+width*4]
        placement = {"group":group_id,"first_image":first,"part_count":parts,
                     "tile_offset_y":offset_y,"x":x,"y":y,"width":width,"height":height,
                     "source_sha256":expected_raw_sha}
        page_groups.append(placement)
        placements.append(dict(placement, page=page_no))
        x += width + 1
        row_h = max(row_h, height)
        used_w, used_h = max(used_w, x), max(used_h, y + height + 1)
        next_image += parts
    if next_image != record_count:
        raise ValueError("GM1 groups do not account for all 512 source records")
    flush()
    index = {
        "format":"SHBE_ATLAS_INDEX_V1","source_asset":args.source_asset,
        "source_asset_sha256":source_sha,"source_manifest_sha256":manifest_sha,
        "reference_repository":REPO,"reference_revision":REV,"reference_license":LICENSE,
        "source_records":record_count,"rendered_groups":expected_groups,
        "pages":pages,"placements":placements,
    }
    (output_dir / "GM1_SHBE_BAKE_MANIFEST.json").write_text(
        json.dumps(index, indent=2, sort_keys=True), encoding="utf-8")
    return {"kind":"GM1","source_asset":args.source_asset,"source_asset_sha256":source_sha,
            "source_manifest_sha256":manifest_sha,"reference_revision":REV,
            "reference_license":LICENSE,"source_records":record_count,
            "rendered_groups":expected_groups,"outputs":pages}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kind", choices=("gm1","tgx"), required=True)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--manifest-sha256", required=True)
    parser.add_argument("--source-asset", required=True)
    parser.add_argument("--reference-output", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--baker-script", type=Path, default=Path("tools/bake/rgba8_image_shbe.py"))
    parser.add_argument("--output-name")
    parser.add_argument("--target-width", type=int)
    parser.add_argument("--target-height", type=int)
    args = parser.parse_args()
    try:
        args.source_root = args.source_root.resolve(strict=True)
        args.manifest = args.manifest.resolve(strict=True)
        args.reference_output = args.reference_output.resolve(strict=True)
        args.baker_script = args.baker_script.resolve(strict=True)
        source, source_sha, manifest_sha = verified_source(
            args.source_root, args.manifest, args.manifest_sha256, args.source_asset)
        output_dir = args.output_dir.resolve()
        if args.kind == "gm1":
            if args.target_width is not None or args.target_height is not None:
                raise ValueError("TGX target dimensions cannot be applied to a GM1 atlas")
            if args.output_name is not None:
                raise ValueError("GM1 page names are deterministic; --output-name is not allowed")
            result = bake_gm1(args, source_sha, manifest_sha, source.stat().st_size, output_dir)
        else:
            result = bake_tgx(args, source_sha, manifest_sha, source.stat().st_size, output_dir)
    except (OSError, UnicodeDecodeError, ValueError, RuntimeError, csv.Error,
            json.JSONDecodeError, struct.error) as exc:
        print(f"GM1_TGX_SHBE_BAKE_FAIL: {exc}", file=sys.stderr)
        return 1
    print(f"GM1_TGX_SHBE_BAKE_PASS kind={result['kind']} source_sha256={result['source_asset_sha256']} outputs={len(result['outputs'])}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
