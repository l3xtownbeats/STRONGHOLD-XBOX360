#!/usr/bin/env python3
"""Build a LOCAL, hash-verified XEX + GOD pair from one complete asset tree.

This tool never fetches assets, never writes NAND/flash, never modifies its
source tree, and never uploads proprietary content. GOD output is created
through the MIT-licensed, commit-pinned xVerter library and read back.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any

class DeliveryError(RuntimeError):
    """Fail-closed delivery error."""


def read_project_title_id() -> int:
    cmake_file = Path(__file__).resolve().parents[2] / "xbox360" / "title-id.cmake"
    if not cmake_file.is_file():
        raise DeliveryError(f"project TitleID source is missing: {cmake_file}")
    source = cmake_file.read_text(encoding="utf-8")
    definitions = re.findall(
        r"^\s*set\(\s*STRONGHOLD_TITLE_ID\s+(0x[0-9a-fA-F]+|[0-9]+)",
        source,
        flags=re.MULTILINE,
    )
    if len(definitions) != 1:
        raise DeliveryError(
            "xbox360/title-id.cmake must contain exactly one STRONGHOLD_TITLE_ID definition"
        )
    value = int(definitions[0], 0)
    if value <= 0 or value > 0xFFFFFFFF:
        raise DeliveryError("project STRONGHOLD_TITLE_ID is outside uint32 range")
    return value


TITLE_ID = read_project_title_id()
GOD_CONTENT_TYPE = 0x00007000
XVERTER_VERSION = "1.5.0"
XVERTER_COMMIT = "41e4bc75977a2e864c2faca0fa1e7943de7daf28"
SHA256_RE = re.compile(r"^[0-9a-fA-F]{64}$")
MIN_COUNTS = {
    ".map": 63,
    ".gm1": 180,
    ".tgx": 500,
    ".bik": 95,
    ".wav": 1900,
}
REQUIRED_FILES = ("stronghold.mlb", "sh.tex", "delete.ani", "hand.ani", "jester.ani", "sword.ani")
REQUIRED_DIRS = ("gm", "gfx", "gfx8", "fx", "maps", "binks", "help")


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def regular_files(root: Path) -> list[Path]:
    if not root.is_dir():
        raise DeliveryError(f"directory not found: {root}")
    files: list[Path] = []
    for current, dirs, names in os.walk(root, followlinks=False):
        base = Path(current)
        for name in list(dirs):
            candidate = base / name
            if candidate.is_symlink():
                raise DeliveryError(f"symlinked directory is not allowed: {candidate}")
        for name in names:
            candidate = base / name
            if candidate.is_symlink() or not candidate.is_file():
                raise DeliveryError(f"non-regular source file is not allowed: {candidate}")
            files.append(candidate)
    return sorted(
        files,
        key=lambda p: (
            p.relative_to(root).as_posix().casefold(),
            p.relative_to(root).as_posix(),
        ),
    )


def parse_sha256_manifest(root: Path, manifest: Path, expected_manifest_sha: str) -> dict[str, str]:
    root = root.resolve(strict=True)
    manifest = manifest.resolve(strict=True)
    try:
        manifest.relative_to(root)
    except ValueError as exc:
        raise DeliveryError("source SHA256SUMS.txt must be inside --asset-root") from exc
    if not SHA256_RE.fullmatch(expected_manifest_sha):
        raise DeliveryError("--source-manifest-sha256 must be a 64-digit SHA-256")
    actual_manifest_sha = sha256_file(manifest)
    if actual_manifest_sha.lower() != expected_manifest_sha.lower():
        raise DeliveryError(
            "source manifest SHA-256 mismatch: "
            f"expected={expected_manifest_sha.lower()} actual={actual_manifest_sha}"
        )

    rows: dict[str, str] = {}
    for line_number, raw in enumerate(manifest.read_text(encoding="utf-8").splitlines(), 1):
        if not raw.strip():
            continue
        fields = raw.split(None, 1)
        if len(fields) != 2 or not SHA256_RE.fullmatch(fields[0]):
            raise DeliveryError(f"malformed SHA256SUMS.txt line {line_number}")
        rel = fields[1].lstrip("* ").strip()
        rel_path = Path(rel)
        if rel_path.is_absolute() or ".." in rel_path.parts or not rel:
            raise DeliveryError(f"unsafe source manifest path on line {line_number}: {rel!r}")
        key = rel_path.as_posix()
        if key in rows:
            raise DeliveryError(f"duplicate source manifest path: {key}")
        target = root / rel_path
        if target.is_symlink() or not target.is_file():
            raise DeliveryError(f"manifest file is missing or not regular: {key}")
        try:
            target.resolve(strict=True).relative_to(root)
        except ValueError as exc:
            raise DeliveryError(f"manifest path escapes source root: {key}") from exc
        actual = sha256_file(target)
        if actual.lower() != fields[0].lower():
            raise DeliveryError(f"source asset SHA-256 mismatch: {key}")
        rows[key] = actual
    if not rows:
        raise DeliveryError("source SHA256SUMS.txt is empty")
    return rows


def validate_original_data(data_root: Path, source_rows: dict[str, str]) -> dict[str, Any]:
    data_root = data_root.resolve(strict=True)
    if data_root.is_symlink() or not data_root.is_dir():
        raise DeliveryError(f"data root is not a regular directory: {data_root}")

    for name in REQUIRED_FILES:
        candidate = data_root / name
        if candidate.is_symlink() or not candidate.is_file() or candidate.stat().st_size == 0:
            raise DeliveryError(f"required original resource is missing or empty: data/{name}")
    for name in REQUIRED_DIRS:
        candidate = data_root / name
        if candidate.is_symlink() or not candidate.is_dir():
            raise DeliveryError(f"required original resource directory is missing: data/{name}")
        if not any(path.is_file() and not path.is_symlink() for path in candidate.rglob("*")):
            raise DeliveryError(f"required original resource directory is empty: data/{name}")

    files = regular_files(data_root)
    prefix = data_root.parent
    data_keys = {path.relative_to(prefix).as_posix() for path in files}
    manifest_keys = set(source_rows)
    missing_manifest_entries = sorted(data_keys - manifest_keys)
    if missing_manifest_entries:
        preview = ", ".join(missing_manifest_entries[:8])
        raise DeliveryError(
            f"{len(missing_manifest_entries)} data files are not covered by source manifest: {preview}"
        )

    counts: dict[str, int] = {}
    for path in files:
        suffix = path.suffix.casefold()
        counts[suffix] = counts.get(suffix, 0) + 1
    for extension, minimum in MIN_COUNTS.items():
        found = counts.get(extension, 0)
        if found < minimum:
            raise DeliveryError(
                f"original content incomplete: {extension} files {found} < required {minimum}"
            )
    return {
        "file_count": len(files),
        "bytes": sum(path.stat().st_size for path in files),
        "extension_counts": dict(sorted(counts.items())),
        "data_files": files,
    }


def validate_xex(xex: Path) -> dict[str, int]:
    if xex.is_symlink() or not xex.is_file() or xex.stat().st_size == 0:
        raise DeliveryError(f"XEX is missing or not a regular file: {xex}")
    if xex.stat().st_size > 8 * 1024 * 1024:
        raise DeliveryError("XEX exceeds the 8 MiB project size budget")
    with xex.open("rb") as stream:
        if stream.read(4) != b"XEX2":
            raise DeliveryError("input executable is not XEX2")
    try:
        from xverter.formats import god as god_format
        with xex.open("rb") as stream:
            info = god_format._parse_xex(stream, 0)
    except Exception as exc:  # noqa: BLE001 - report the executable parser failure
        raise DeliveryError(f"xVerter could not parse XEX execution metadata: {exc}") from exc
    if info.get("title_id") != TITLE_ID:
        raise DeliveryError(
            f"XEX TitleID mismatch: expected 0x{TITLE_ID:08X}, "
            f"found 0x{int(info.get('title_id', 0)):08X}"
        )
    return info


def hash_tree(root: Path) -> dict[str, str]:
    return {
        path.relative_to(root).as_posix(): sha256_file(path)
        for path in regular_files(root)
    }


def validate_fat32_payload(root: Path) -> dict[str, int]:
    """Fail closed when a single deliverable file cannot fit on FAT32."""
    maximum = 0xFFFFFFFF
    files = regular_files(root)
    oversized = [(path, path.stat().st_size) for path in files if path.stat().st_size > maximum]
    if oversized:
        path, size = oversized[0]
        raise DeliveryError(
            f"FAT32 single-file limit exceeded: {path.relative_to(root)} "
            f"is {size} bytes (maximum {maximum}); runtime segment support is required"
        )
    return {"files": len(files), "max_file_bytes": max((p.stat().st_size for p in files), default=0)}


def write_json(path: Path, value: Any) -> None:
    path.write_text(
        json.dumps(value, indent=2, sort_keys=True, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )


def compare_trees(expected: Path, actual: Path) -> dict[str, Any]:
    left = hash_tree(expected)
    right = hash_tree(actual)
    missing = sorted(set(left) - set(right))
    extra = sorted(set(right) - set(left))
    different = sorted(key for key in set(left) & set(right) if left[key] != right[key])
    if missing or extra or different:
        raise DeliveryError(
            "GOD round-trip differs from standalone XEX tree: "
            f"missing={missing[:5]} extra={extra[:5]} different={different[:5]}"
        )
    return {"files": len(left), "sha256_tree": hashlib.sha256(
        json.dumps(left, sort_keys=True, separators=(",", ":")).encode("utf-8")
    ).hexdigest()}


def build(args: argparse.Namespace) -> Path:
    if args.asset_root.is_symlink():
        raise DeliveryError("asset root must not be a symlink")
    asset_root = args.asset_root.resolve(strict=True)
    data_candidate = asset_root / "data"
    if data_candidate.is_symlink() or not data_candidate.is_dir():
        raise DeliveryError("asset root must contain a real, non-symlink data/ directory")
    data_root = data_candidate.resolve(strict=True)
    manifest_candidate = asset_root / args.source_manifest
    if manifest_candidate.is_symlink() or not manifest_candidate.is_file():
        raise DeliveryError("source manifest must be a regular, non-symlink file")
    source_manifest = manifest_candidate.resolve(strict=True)
    if args.output_dir.is_symlink():
        raise DeliveryError("output directory must not be a symlink")
    output_root = args.output_dir.resolve()
    if output_root.exists():
        raise DeliveryError(f"output directory already exists; refusing overwrite: {output_root}")
    try:
        output_root.relative_to(asset_root)
    except ValueError:
        pass
    else:
        raise DeliveryError("output directory must be outside the source asset root")

    source_rows = parse_sha256_manifest(
        asset_root, source_manifest, args.source_manifest_sha256
    )
    content = validate_original_data(data_root, source_rows)

    try:
        import xverter
        from xverter import api as xverter_api
        from xverter.formats import god as god_format
    except ImportError as exc:
        raise DeliveryError(
            "xVerter is not installed. Install the pinned MIT source: "
            f"python3 -m pip install "
            f"'git+https://github.com/blank-query/xverter.git@{XVERTER_COMMIT}'"
        ) from exc
    if xverter.__version__ != XVERTER_VERSION:
        raise DeliveryError(
            f"xVerter version mismatch: expected {XVERTER_VERSION}, got {xverter.__version__}"
        )

    if args.xex.is_symlink():
        raise DeliveryError("XEX input must not be a symlink")
    xex = args.xex.resolve(strict=True)
    xex_info = validate_xex(xex)

    output_root.parent.mkdir(parents=True, exist_ok=True)
    staging = Path(tempfile.mkdtemp(prefix=f".{output_root.name}.staging-", dir=output_root.parent))
    try:
        game_root = staging / "D2_XEX" / "Stronghold360"
        game_root.mkdir(parents=True)
        shutil.copyfile(xex, game_root / "StrongholdXbox360.xex")
        shutil.copyfile(xex, game_root / "default.xex")
        shutil.copytree(data_root, game_root / "data", symlinks=False)

        # Prove the two executable names are the same payload before GOD build.
        if sha256_file(game_root / "StrongholdXbox360.xex") != sha256_file(game_root / "default.xex"):
            raise DeliveryError("standalone executable names are not byte-identical")
        game_tree_before_god = hash_tree(game_root)

        # D3 is a loose FAT32-compatible tree at the requested retail content path.
        usb_content_root = (
            staging / "D3_USB" / "Content" / "0000000000000000" /
            f"{TITLE_ID:08X}" / f"{GOD_CONTENT_TYPE:08X}"
        )
        usb_content_root.parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(game_root, usb_content_root, symlinks=False)
        usb_fat32 = validate_fat32_payload(usb_content_root)
        usb_parity = compare_trees(game_root, usb_content_root)

        god_title_root = (
            staging / "D1_GOD" / "Content" /
            "0000000000000000" / f"{TITLE_ID:08X}"
        )
        god_title_root.mkdir(parents=True)
        # xVerter API treats out_dir as the TitleID directory and itself
        # creates the 00007000 content-type level beneath it.
        header_path = Path(xverter_api.convert(
            str(game_root),
            str(god_title_root),
            out_kind="god",
            verify=True,
        )).resolve(strict=True)

        header = god_format.parse_header(str(header_path))
        if header.get("content_type") != GOD_CONTENT_TYPE:
            raise DeliveryError(
                f"GOD content type mismatch: expected 0x{GOD_CONTENT_TYPE:08X}, "
                f"found 0x{int(header.get('content_type', 0)):08X}"
            )
        if header.get("title_id") != TITLE_ID:
            raise DeliveryError("GOD header TitleID differs from project TitleID")
        if not header.get("header_hash_ok"):
            raise DeliveryError("GOD header's own integrity hash failed")
        if not Path(str(header_path) + ".data").is_dir():
            raise DeliveryError("xVerter did not create the paired .data payload directory")

        # Independent full read-back: validate the entire MHT chain and every
        # 4 KiB data block, not just the package header.
        god_format.convert(str(header_path), None, verify_only=True)

        # Extract the newly built GOD through xVerter's own reader and compare
        # every path + SHA-256 to the exact game tree used for both formats.
        roundtrip = staging / ".god-roundtrip"
        command = [
            sys.executable, "-m", "xverter", "convert",
            str(header_path), "-o", str(roundtrip) + os.sep,
        ]
        completed = subprocess.run(
            command, capture_output=True, text=True, timeout=args.timeout, check=False
        )
        if completed.returncode != 0:
            raise DeliveryError(
                "xVerter GOD extraction failed: " +
                (completed.stderr.strip() or completed.stdout.strip())[-1600:]
            )
        parity = compare_trees(game_root, roundtrip)
        shutil.rmtree(roundtrip)

        readme = staging / "README_FULL_DELIVERY.txt"
        readme.write_text(
            f"""STRONGHOLD 2001 — XBOX 360 LOCAL DUAL DELIVERY
Source label: {args.source_label}
Source provenance: {args.source_provenance}
Source manifest SHA-256: {sha256_file(source_manifest)}
Source manifest expected SHA-256: {args.source_manifest_sha256.lower()}
XEX SHA-256: {sha256_file(xex)}
XEX TitleID: 0x{TITLE_ID:08X}
GOD content type: 0x{GOD_CONTENT_TYPE:08X}
xVerter: {XVERTER_VERSION} ({XVERTER_COMMIT})

D2 — standalone XEX:
  Copy D2_XEX/Stronghold360 to Hdd1:\\Games\\Stronghold360\\ or USB.
  Launch default.xex from Aurora or XeXMenu.

D3 — USB/FAT32 loose content tree:
  Copy D3_USB/Content/0000000000000000/ to the USB root's Content directory.
  The game tree is under {TITLE_ID:08X}/{GOD_CONTENT_TYPE:08X}/default.xex
  with data/ beside it. Launch default.xex manually from XeXMenu/Aurora.
  Every file is checked against the FAT32 4 GiB - 1 byte limit; oversized
  files fail closed (no unsupported runtime splitting is attempted).

D1 — GOD:
  Copy D1_GOD/Content/0000000000000000/ to the console's Content directory.
  Aurora can scan the GOD folder. Microsoft dashboard discovery uses the
  standard Content/0000000000000000/<TitleID>/00007000 layout.

DashLaunch autoboot (RGH/JTAG):
  Configure the Default path to Hdd:\\Games\\Stronghold360\\default.xex
  in DashLaunch and save launch.ini to HDD. Keep a recoverable dashboard
  path/button configured. This package does not modify launch.ini.

BadUpdate:
  after_patch.xex is not generated by this packager. Do not treat either
  XEX as an after-patch loader.

NAND/flash:
  The port and all three delivery trees have no NAND/flash dependency. Keep launch.ini
  and all persistent game data on HDD/USB/device storage only.

Xbox Live:
  Do not sign into an Xbox Live profile while running unsigned homebrew.

INTEGRITY:
  All three delivery trees were built from one source tree. GOD full hash-tree
  verification and GOD-to-XEX-tree extraction parity passed before this
  package directory was committed. SHA256SUMS.txt verifies every output file.

LEGAL:
  This packager is for private local use with a lawfully owned original game.
  The D2 folder and GOD payload contain proprietary game data. Do not upload
  them to a public repository, public CI artifact, or public release.

CONSOLE ACCEPTANCE:
  Package creation does not prove a physical Xbox 360 launch or gameplay.
  Record real Freeboot/RGH/JTAG tests separately before v1.0 acceptance.
""",
            encoding="utf-8",
        )

        manifest = {
            "schema_version": 1,
            "delivery": ["D1_GOD", "D2_XEX", "D3_USB"],
            "title_id": f"0x{TITLE_ID:08X}",
            "god_content_type": f"0x{GOD_CONTENT_TYPE:08X}",
            "xex_sha256": sha256_file(xex),
            "source_label": args.source_label,
            "source_provenance": args.source_provenance,
            "source_manifest_sha256": sha256_file(source_manifest),
            "source_manifest_expected_sha256": args.source_manifest_sha256.lower(),
            "xverter": {
                "version": XVERTER_VERSION,
                "repository": "blank-query/xverter",
                "commit": XVERTER_COMMIT,
                "license": "MIT",
            },
            "content_inventory": {
                "files": content["file_count"],
                "bytes": content["bytes"],
                "extension_counts": content["extension_counts"],
                "minimums": MIN_COUNTS,
            },
            "god": {
                "header_relative_path": header_path.relative_to(staging).as_posix(),
                "header_sha256": sha256_file(header_path),
                "content_type": header["content_type"],
                "title_id": header["title_id"],
                "media_id": header["media_id"],
                "data_directory": Path(str(header_path) + ".data").relative_to(staging).as_posix(),
                "roundtrip_parity": parity,
            },
            "standalone": {
                "default_xex_sha256": sha256_file(game_root / "default.xex"),
                "named_xex_sha256": sha256_file(game_root / "StrongholdXbox360.xex"),
                "tree_files": len(game_tree_before_god),
                "tree_sha256": hashlib.sha256(
                    json.dumps(game_tree_before_god, sort_keys=True, separators=(",", ":")).encode("utf-8")
                ).hexdigest(),
            },
            "usb_loose_content": {
                "content_root": usb_content_root.relative_to(staging).as_posix(),
                "roundtrip_parity": usb_parity,
                "fat32": usb_fat32,
            },
            "xex_execution_info": xex_info,
            "public_upload_allowed": False,
            "physical_freeboot_acceptance": "PENDING",
            "v1_0_authorization": "PENDING",
        }
        write_json(staging / "PACKAGE_MANIFEST.json", manifest)

        # The top-level hash manifest covers every deliverable file except itself.
        rows = []
        for path in regular_files(staging):
            rel = path.relative_to(staging).as_posix()
            if rel == "SHA256SUMS.txt":
                continue
            rows.append(f"{sha256_file(path)}  {rel}")
        (staging / "SHA256SUMS.txt").write_text("\n".join(rows) + "\n", encoding="utf-8")

        # Final independent manifest readback.
        for line in (staging / "SHA256SUMS.txt").read_text(encoding="utf-8").splitlines():
            digest, rel = line.split(None, 1)
            target = staging / rel
            if target.is_symlink() or not target.is_file() or sha256_file(target) != digest:
                raise DeliveryError(f"output SHA256SUMS verification failed: {rel}")

        os.replace(staging, output_root)
        return output_root
    except BaseException:
        shutil.rmtree(staging, ignore_errors=True)
        raise


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--asset-root", type=Path, required=True,
                        help="root containing data/ and SHA256SUMS.txt")
    parser.add_argument("--source-manifest", default="SHA256SUMS.txt")
    parser.add_argument("--source-manifest-sha256", required=True,
                        help="independently recorded SHA-256 of source SHA256SUMS.txt")
    parser.add_argument("--source-label", required=True,
                        help="human-readable original game/source release label")
    parser.add_argument("--source-provenance", required=True,
                        help="source edition/disc/archive and immutable location or reference")
    parser.add_argument("--xex", type=Path, required=True,
                        help="built StrongholdXbox360.xex")
    parser.add_argument("--output-dir", type=Path, required=True,
                        help="new local output directory; must not already exist")
    parser.add_argument("--timeout", type=int, default=3600)
    args = parser.parse_args()
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    if not args.source_label.strip() or not args.source_provenance.strip():
        parser.error("--source-label and --source-provenance must be non-empty")
    try:
        output = build(args)
    except (OSError, DeliveryError, subprocess.SubprocessError) as error:
        print(f"DUAL_DELIVERY_FAIL: {error}", file=sys.stderr)
        return 2
    print(f"DUAL_DELIVERY_PASS: local_only output={output}")
    print(f"SHA256SUMS={output / 'SHA256SUMS.txt'}")
    print("GOD parity=PASS; standalone/GOD source tree identical")
    print("PUBLIC_UPLOAD_ALLOWED=false; PHYSICAL_FREEBOOT_ACCEPTANCE=PENDING")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
