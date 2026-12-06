#!/usr/bin/env python3
"""Verify and inventory the owner-authorized supplemental Stronghold DE RAR set.

The script never publishes or copies extracted game payloads. It verifies the
archive volume identity against ARHIVE_LOCK.json, asks 7-Zip to test all RAR
blocks/CRCs, and emits a metadata-only inventory for asset-selection work.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import subprocess
import sys
from collections import Counter
from datetime import datetime, timezone
from pathlib import Path


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def git_blob_sha1(path: Path) -> str:
    size = path.stat().st_size
    digest = hashlib.sha1()
    digest.update(f"blob {size}\0".encode("ascii"))
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def parse_slt(text: str) -> list[dict[str, object]]:
    rows: list[dict[str, object]] = []
    for block in re.split(r"\r?\n\r?\n", text):
        values: dict[str, str] = {}
        for line in block.splitlines():
            if " = " in line:
                key, value = line.split(" = ", 1)
                values[key] = value
        name = values.get("Path")
        if not name or "Size" not in values or values.get("Folder") == "+":
            continue
        size = int(values["Size"])
        crc = values.get("CRC", "").lower()
        suffix = Path(name).suffix.lower()
        rows.append({
            "path": name.replace("\\", "/"),
            "bytes": size,
            "crc32": crc or None,
            "extension": suffix or "[none]",
        })
    return rows


def run_logged(command: list[str], log_path: Path) -> subprocess.CompletedProcess[str]:
    result = subprocess.run(command, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, check=False)
    log_path.write_text(result.stdout, encoding="utf-8", errors="replace")
    return result


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--archive-dir", type=Path, required=True)
    parser.add_argument("--lock", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--revision", default="unknown")
    args = parser.parse_args()

    archive_dir = args.archive_dir
    output_dir = args.output
    output_dir.mkdir(parents=True, exist_ok=True)
    lock = json.loads(args.lock.read_text(encoding="utf-8"))
    expected = sorted(
        (item for item in lock.get("tracked_files", [])
         if item.get("set") == "DE_ASSETS"),
        key=lambda item: item["path"],
    )
    if len(expected) != 8:
        raise SystemExit(f"DE_ARCHIVE_BLOCKED: lock contains {len(expected)} DE_ASSETS volumes, expected 8")

    volume_report = []
    for ordinal, item in enumerate(expected, start=1):
        relative = item["path"]
        part_match = re.search(r"part(\d{2})\.rar$", relative, re.IGNORECASE)
        if part_match is None or int(part_match.group(1)) != ordinal:
            raise SystemExit(f"DE_ARCHIVE_BLOCKED: volume sequence is not 01..08 at {relative}")
        path = Path(relative)
        if path.parts[0] != archive_dir.name and archive_dir.name != "ARHIVE":
            path = archive_dir / path.name
        else:
            path = Path(*path.parts)
        if not path.is_file():
            raise SystemExit(f"DE_ARCHIVE_BLOCKED: missing volume {path}")
        size = path.stat().st_size
        blob_sha1 = git_blob_sha1(path)
        if size != int(item["size_bytes"]):
            raise SystemExit(f"DE_ARCHIVE_BLOCKED: size mismatch for {relative}: {size}")
        if blob_sha1 != item["git_blob_sha1"]:
            raise SystemExit(f"DE_ARCHIVE_BLOCKED: Git blob SHA-1 mismatch for {relative}")
        volume_report.append({
            "path": relative,
            "bytes": size,
            "git_blob_sha1": blob_sha1,
            "sha256": sha256_file(path),
        })

    seven_zip = shutil.which("7z") or shutil.which("7zz")
    if not seven_zip:
        raise SystemExit("DE_ARCHIVE_BLOCKED: 7z/7zz executable not installed")
    first_volume = Path(expected[0]["path"])
    if not first_volume.is_file():
        first_volume = archive_dir / first_volume.name

    test = run_logged(
        [seven_zip, "t", "-y", "-bb1", "-p-", str(first_volume)],
        output_dir / "rar_test.log",
    )
    if test.returncode != 0:
        print((output_dir / "rar_test.log").read_text(encoding="utf-8", errors="replace")[-12000:])
        raise SystemExit(f"DE_ARCHIVE_BLOCKED: 7-Zip integrity test exited {test.returncode}")

    listing = run_logged(
        [seven_zip, "l", "-slt", "-sccUTF-8", str(first_volume)],
        output_dir / "rar_listing.log",
    )
    if listing.returncode != 0:
        print((output_dir / "rar_listing.log").read_text(encoding="utf-8", errors="replace")[-12000:])
        raise SystemExit(f"DE_ARCHIVE_BLOCKED: 7-Zip inventory exited {listing.returncode}")

    rows = parse_slt(listing.stdout)
    if not rows:
        raise SystemExit("DE_ARCHIVE_BLOCKED: archive integrity passed but file inventory is empty")
    extensions = Counter(row["extension"] for row in rows)
    candidates = {
        "native_gm1": extensions[".gm1"],
        "legacy_map": extensions[".map"],
        "legacy_tgx": extensions[".tgx"],
        "legacy_gfx": extensions[".gfx"],
        "png": extensions[".png"],
        "dds": extensions[".dds"],
        "unity_assets": extensions[".assets"],
        "unity_resource_streams": extensions[".ress"],
        "unity_assetbundles": extensions[".bundle"] + extensions[".assetbundle"],
        "wav": extensions[".wav"],
        "raw_audio": extensions[".raw"],
        "bik_video": extensions[".bik"],
        "fonts": extensions[".ttf"] + extensions[".otf"] + extensions[".fnt"],
    }
    total_payload_bytes = sum(int(row["bytes"]) for row in rows)
    report = {
        "schema": "stronghold_de_archive_audit_v1",
        "created_at_utc": datetime.now(timezone.utc).isoformat(),
        "repository_revision": args.revision,
        "source_lock": "ARHIVE_LOCK.json / set DE_ASSETS",
        "archive": {
            "volume_count": len(volume_report),
            "volume_bytes": sum(row["bytes"] for row in volume_report),
            "volumes": volume_report,
            "rar_integrity_test": "PASS",
            "rar_integrity_log": "rar_test.log",
            "inventory_log": "rar_listing.log",
        },
        "payload_inventory": {
            "file_count": len(rows),
            "total_uncompressed_bytes": total_payload_bytes,
            "extension_counts": dict(sorted(extensions.items())),
            "candidates": candidates,
            "entries": rows,
        },
        "promotion": {
            "runtime_promoted": False,
            "release_included": False,
            "reason": "Inventory and RAR CRC verification only; format, semantics, visual fidelity and Xenos load cost still require per-resource validation.",
        },
    }
    report_path = output_dir / "de_asset_archive_audit.json"
    report_path.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(
        "DE_ARCHIVE_AUDIT_PASS "
        f"volumes={len(volume_report)} files={len(rows)} "
        f"bytes={total_payload_bytes} "
        f"gm1={candidates['native_gm1']} map={candidates['legacy_map']} "
        f"assets={candidates['unity_assets']} resS={candidates['unity_resource_streams']} "
        f"bundles={candidates['unity_assetbundles']} png={candidates['png']} "
        f"wav={candidates['wav']} raw={candidates['raw_audio']}"
    )
    print(f"REPORT={report_path}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, KeyError, json.JSONDecodeError) as error:
        print(f"DE_ARCHIVE_BLOCKED: {error}", file=sys.stderr)
        raise SystemExit(2)
