#!/usr/bin/env python3
"""Verify byte-preserving staging of the pinned public Stronghold HD archive subset.

The default 104/180/527 MAP/GM1/TGX counts identify the current 23-volume
repository subset; they are not a full-HD-corpus completeness claim.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
from collections import Counter
from pathlib import Path
from typing import Any

HD_EXE_BYTES = 2_787_616
HD_EXE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
REMOVED_PC_SUFFIXES = {".exe", ".dll", ".xex", ".xbe", ".elf", ".so"}
MANIFEST_NAME = "HD_CORE_ASSET_MANIFEST.json"


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def is_pc_executable(path: Path) -> bool:
    return path.suffix.casefold() in REMOVED_PC_SUFFIXES


def audit_gamedata(
    source_root: Path,
    data_root: Path,
    *,
    exe_bytes: int = HD_EXE_BYTES,
    exe_sha256: str = HD_EXE_SHA256,
    # Current public 23-volume archive subset. The separate Library corpus is
    # larger (179 MAP / 180 GM1 / 534 TGX) and is intentionally not implied here.
    expected_map_count: int = 104,
    expected_gm1_count: int = 180,
    expected_tgx_count: int = 527,
) -> dict[str, Any]:
    print("HD_GAMEDATA_AUDIT_STAGE=BEGIN", flush=True)
    print(f"HD_GAMEDATA_SOURCE_PRESENT={source_root.exists()} DATA_PRESENT={data_root.exists()}", flush=True)
    source = source_root.resolve(strict=True)
    target = data_root.resolve(strict=True)
    print(f"HD_GAMEDATA_ROOTS source={source.name} target={target.name}", flush=True)
    if not source.is_dir() or not target.is_dir():
        raise ValueError("source Stronghold HD root and GameData must both be directories")
    if source == target or source in target.parents or target in source.parents:
        raise ValueError("source Stronghold HD root and GameData must be disjoint")

    all_source = sorted(source.rglob("*"), key=lambda path: path.as_posix().casefold())
    symlinks = [path for path in all_source if path.is_symlink()]
    if symlinks:
        raise ValueError(f"source Stronghold HD root contains symlink: {symlinks[0]}")
    source_files = [path for path in all_source if path.is_file()]
    print(f"HD_GAMEDATA_SOURCE_SCAN files={len(source_files)} symlinks={len(symlinks)}", flush=True)
    original_exes = [
        path for path in source_files
        if path.name.casefold() == "stronghold.exe"
    ]
    if len(original_exes) != 1:
        raise ValueError(f"expected exactly one Stronghold.exe in Stronghold HD source root, got {len(original_exes)}")
    original_exe = original_exes[0]
    actual_exe_bytes = original_exe.stat().st_size
    actual_exe_sha256 = sha256_file(original_exe)
    print(
        f"HD_GAMEDATA_PE32 bytes={actual_exe_bytes} sha256={actual_exe_sha256}",
        flush=True,
    )
    if actual_exe_bytes != exe_bytes or actual_exe_sha256 != exe_sha256:
        raise ValueError("Stronghold HD source root Stronghold.exe does not match the pinned HD 1.11 PE32")

    expected: dict[str, dict[str, Any]] = {}
    for path in source_files:
        if is_pc_executable(path):
            continue
        relative = path.relative_to(source).as_posix()
        expected[relative.casefold()] = {
            "path": relative,
            "bytes": path.stat().st_size,
            "sha256": sha256_file(path),
        }

    mismatches: list[str] = []
    for key, item in expected.items():
        staged = target.joinpath(*Path(item["path"]).parts)
        if staged.is_symlink() or not staged.is_file():
            mismatches.append(f"missing:{item['path']}")
            continue
        if staged.stat().st_size != item["bytes"]:
            mismatches.append(f"size:{item['path']}")
            continue
        if sha256_file(staged) != item["sha256"]:
            mismatches.append(f"sha256:{item['path']}")
    print(
        f"HD_GAMEDATA_ASSET_COMPARE expected={len(expected)} mismatches={len(mismatches)}",
        flush=True,
    )
    if mismatches:
        raise ValueError("GameData is not a byte-identical HD asset stage: " + "; ".join(mismatches[:20]))

    staged_exe = target / "Stronghold.exe.bin"
    if staged_exe.is_symlink() or not staged_exe.is_file():
        raise ValueError("Stronghold.exe.bin missing from GameData")
    if staged_exe.stat().st_size != exe_bytes or sha256_file(staged_exe) != exe_sha256:
        raise ValueError("Stronghold.exe.bin does not match pinned HD 1.11 PE32")

    ext_counts = Counter(Path(item["path"]).suffix.casefold() for item in expected.values())
    map_count = ext_counts[".map"]
    gm1_count = ext_counts[".gm1"]
    tgx_count = ext_counts[".tgx"]
    print(
        f"HD_GAMEDATA_FORMAT_COUNTS map={map_count} gm1={gm1_count} tgx={tgx_count}",
        flush=True,
    )
    expected_counts = (expected_map_count, expected_gm1_count, expected_tgx_count)
    actual_counts = (map_count, gm1_count, tgx_count)
    if actual_counts != expected_counts:
        raise ValueError(
            "original HD resource counts mismatch: "
            f"expected map/gm1/tgx={expected_counts}, got={actual_counts}"
        )

    return {
        "schema": "stronghold_hd_core_asset_manifest_v1",
        "source_executable": {
            "source_bytes": exe_bytes,
            "source_sha256": exe_sha256,
            "staged_path": "Stronghold.exe.bin",
        },
        "source_root": source.name,
        "source_file_count": len(source_files),
        "excluded_pc_binary_count": sum(is_pc_executable(path) for path in source_files),
        "byte_identical_staged_asset_count": len(expected),
        "byte_identical_staged_asset_bytes": sum(item["bytes"] for item in expected.values()),
        "extension_counts": dict(sorted(ext_counts.items())),
        "maps": map_count,
        "gm1": gm1_count,
        "tgx": tgx_count,
        "map_catalog": [
            {
                "name": Path(expected[key]["path"]).stem,
                "path": expected[key]["path"],
                "size_bytes": expected[key]["bytes"],
                "sha256": expected[key]["sha256"],
                "kind": (
                    "numbered_mission_map"
                    if re.fullmatch(r"mission[0-9]+", Path(expected[key]["path"]).stem, re.IGNORECASE)
                    else "scenario_or_user_map"
                ),
            }
            for key in sorted(expected)
            if Path(expected[key]["path"]).suffix.casefold() == ".map"
        ],
        "assets": [expected[key] for key in sorted(expected)],
        "policy": "original Stronghold HD root assets copied byte-for-byte; PC executable/library modules excluded; no Stronghold 2001 or DE assets substituted",
    }


def write_manifest(data_root: Path, manifest: dict[str, Any]) -> Path:
    target = data_root / MANIFEST_NAME
    target.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    map_catalog = {
        "schema": "stronghold_hd_map_catalog_v1",
        "source_sha256": manifest["source_executable"]["source_sha256"],
        "map_count": len(manifest["map_catalog"]),
        "maps": manifest["map_catalog"],
    }
    map_catalog_path = data_root / "HD_MAP_CATALOG.json"
    map_catalog_path.write_text(
        json.dumps(map_catalog, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    sums = data_root / "HD_CORE_ASSET_SHA256SUMS.txt"
    with sums.open("w", encoding="utf-8", newline="\n") as stream:
        for item in manifest["assets"]:
            stream.write(f"{item['sha256']}  {item['path']}\n")
        exe = manifest["source_executable"]
        stream.write(f"{exe['source_sha256']}  {exe['staged_path']}\n")
        digest = sha256_file(target)
        stream.write(f"{digest}  {MANIFEST_NAME}\n")
        stream.write(f"{sha256_file(map_catalog_path)}  HD_MAP_CATALOG.json\n")
    return target


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--data-root", type=Path, required=True)
    args = parser.parse_args()
    try:
        result = audit_gamedata(args.source_root, args.data_root)
        manifest_path = write_manifest(args.data_root, result)
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"HD_GAMEDATA_INVENTORY_FAIL: {error}\n")
    print(
        "HD_GAMEDATA_INVENTORY_PASS "
        f"files={result['byte_identical_staged_asset_count']} "
        f"bytes={result['byte_identical_staged_asset_bytes']} "
        f"maps={result['maps']} gm1={result['gm1']} tgx={result['tgx']} "
        f"excluded_pc_binaries={result['excluded_pc_binary_count']}"
    )
    print(f"MANIFEST={manifest_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
