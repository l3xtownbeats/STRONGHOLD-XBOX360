#!/usr/bin/env python3
"""Validate private asset provenance without embedding game data in this repository."""
from __future__ import annotations
import argparse
import json
import re
import sys
from pathlib import Path

HEX40 = re.compile(r"^[0-9a-f]{40}$")
HEX64 = re.compile(r"^[0-9a-f]{64}$")
REQUIRED_PRIVATE_FILES = {"data/gm/tile_land8.gm1", "data/maps/mission0.map"}

def validate_lock(lock: dict) -> dict:
    if lock.get("schema_version") != 2:
        raise ValueError("SOURCE_LOCK schema_version must be 2")
    source = lock.get("private_asset_source")
    if not isinstance(source, dict) or source.get("status") not in {"awaiting_private_source", "verified"}:
        raise ValueError("private_asset_source missing or invalid")
    if set(source.get("required_files", [])) != REQUIRED_PRIVATE_FILES:
        raise ValueError("private asset required_files do not match bake contract")
    for ref in lock.get("external_references", []):
        if not ref.get("repository") or not ref.get("path") or not HEX40.fullmatch(ref.get("commit", "")):
            raise ValueError(f"external reference is not immutable: {ref.get('id')}")
    if source["status"] == "awaiting_private_source":
        if source.get("repository") is not None or source.get("commit") is not None or source.get("manifest_sha256") is not None:
            raise ValueError("awaiting_private_source must not claim repository, commit or manifest SHA-256")
    else:
        if not isinstance(source.get("repository"), str) or not source["repository"]:
            raise ValueError("verified private source requires repository")
        if not HEX40.fullmatch(source.get("commit", "")) or not HEX64.fullmatch(source.get("manifest_sha256", "")):
            raise ValueError("verified private source requires immutable commit and manifest SHA-256")
    library = lock.get("user_library_snapshot")
    if library is not None:
        if library.get("status") != "verified_user_library_snapshot_not_ci_mounted":
            raise ValueError("user_library_snapshot status is invalid")
        source_archive = library.get("source_archive", {})
        package = library.get("private_package_zip", {})
        if not HEX64.fullmatch(source_archive.get("sha256", "")):
            raise ValueError("user Library source archive SHA-256 is invalid")
        if not HEX64.fullmatch(package.get("sha256", "")) or not HEX64.fullmatch(package.get("manifest_sha256", "")):
            raise ValueError("user Library package or manifest SHA-256 is invalid")
        if package.get("manifest_entries") != 837 or package.get("manifest_check") != "837/837 PASS":
            raise ValueError("user Library manifest verification count is invalid")
        if package.get("source_archive_to_zip_content_match") != "837/837 PASS":
            raise ValueError("source archive/ZIP content match is not complete")
        if library.get("ci_mounted") is not False:
            raise ValueError("user Library assets must remain explicitly unmounted in CI")
        corrected = library.get("corrected_bake_candidate")
        if corrected is not None:
            if corrected.get("status") != "private_bake_candidate_validated_not_runtime_integrated":
                raise ValueError("corrected private bake candidate status is invalid")
            if not HEX64.fullmatch(corrected.get("sha256", "")) or not HEX64.fullmatch(corrected.get("zip_sha256", "")):
                raise ValueError("corrected private bake candidate SHA-256 is invalid")
            if (corrected.get("width"), corrected.get("height")) != (512, 577):
                raise ValueError("corrected private bake dimensions are invalid")
            if (corrected.get("groups"), corrected.get("pixels"), corrected.get("pixel_mismatches")) != (512, 258240, 0):
                raise ValueError("corrected private bake pixel validation is invalid")
            if corrected.get("runtime_integrated") is not False or corrected.get("ci_mounted") is not False:
                raise ValueError("private bake candidate must remain explicitly unintegrated and unmounted")
    god = lock.get("pending_sources", {}).get("god_reference", {})
    if god.get("status") != "awaiting_source" or god.get("repository_path") is not None or god.get("sha256") is not None:
        raise ValueError("GOD source must remain awaiting_source until provenance and SHA-256 exist")
    return source

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("lock", type=Path)
    parser.add_argument("--check-private-state", action="store_true")
    args = parser.parse_args()
    try:
        source = validate_lock(json.loads(args.lock.read_text(encoding="utf-8")))
        if not args.check_private_state:
            raise ValueError("select --check-private-state")
        library = json.loads(args.lock.read_text(encoding="utf-8")).get("user_library_snapshot")
        if library is not None:
            package = library["private_package_zip"]
            print(f"USER_LIBRARY_SNAPSHOT_VALID assets={package['manifest_entries']} manifest_sha256={package['manifest_sha256']} ci_mounted=0")
        print("PRIVATE_SOURCE_PENDING required_files=2" if source["status"] == "awaiting_private_source"
              else f"PRIVATE_SOURCE_LOCK_VALID commit={source['commit']}")
        return 0
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(f"SOURCE_LOCK_FAIL {exc}", file=sys.stderr)
        return 1

if __name__ == "__main__":
    raise SystemExit(main())
