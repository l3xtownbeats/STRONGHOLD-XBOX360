#!/usr/bin/env python3
"""Fail-closed final milestone validator and reproducible host-test runner."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path
from typing import Any

REQUIRED_GATES = ("G1", "G2", "G3", "G4", "G5", "G5b", "G6", "G7", "G8", "G9")
REQUIRED_SYSTEMS = ("terrain", "map", "gm1", "graphics", "buildings", "units", "menus",
                    "input", "save_load", "audio", "video")
HEX_40 = re.compile(r"^[0-9a-f]{40}$", re.IGNORECASE)
HEX_64 = re.compile(r"^[0-9a-f]{64}$", re.IGNORECASE)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def verify_file(root: Path, entry: Any, label: str, errors: list[str]) -> Path | None:
    if not isinstance(entry, dict):
        errors.append(f"{label}: expected {{" + '"path": "...", "sha256": "..."}')
        return None
    rel, expected = entry.get("path"), entry.get("sha256")
    if not isinstance(rel, str) or not rel:
        errors.append(f"{label}: missing relative path")
        return None
    if not isinstance(expected, str) or not HEX_64.fullmatch(expected):
        errors.append(f"{label}: missing/invalid SHA-256")
        return None
    candidate = (root / rel).resolve()
    try:
        candidate.relative_to(root.resolve())
    except ValueError:
        errors.append(f"{label}: path escapes repository root: {rel}")
        return None
    if not candidate.is_file():
        errors.append(f"{label}: file does not exist: {rel}")
        return None
    actual = sha256_file(candidate)
    if actual.lower() != expected.lower():
        errors.append(f"{label}: SHA-256 mismatch for {rel}")
        return None
    return candidate


def validate_ledger(ledger: Any) -> list[str]:
    errors: list[str] = []
    if not isinstance(ledger, dict) or not isinstance(ledger.get("gates"), dict):
        return ["gates.status: missing gates object"]
    for gate in REQUIRED_GATES:
        item = ledger["gates"].get(gate)
        if not isinstance(item, dict):
            errors.append(f"{gate}: missing gate record")
            continue
        if item.get("status") != "closed":
            errors.append(f"{gate}: status is {item.get('status')!r}, expected 'closed'")
        run_id = item.get("run_id")
        if not isinstance(run_id, int) or isinstance(run_id, bool) or run_id <= 0:
            errors.append(f"{gate}: missing positive successful evidence run_id")
    god = ledger.get("milestones", {}).get("M-GOD") if isinstance(ledger.get("milestones"), dict) else None
    if isinstance(god, dict):
        if god.get("status") == "closed":
            for key in ("run_id", "sample_sha256", "package_sha256", "mount_evidence"):
                if not god.get(key):
                    errors.append(f"M-GOD: closed without {key}")
            if god.get("xex_cmp") != 0:
                errors.append("M-GOD: closed without inner-XEX cmp=0")
        elif god.get("run_id") not in (None, 0):
            errors.append("M-GOD: non-closed status must not carry a closure run_id")
    return errors


def validate_manifest(root: Path, path: Path, ledger: dict[str, Any],
                      expected_commit: str | None = None) -> list[str]:
    errors: list[str] = []
    if not path.is_file():
        return [f"final milestone manifest is missing: {path}",
                "Do not create it until the real terrain, gameplay, hardware, fuzz and soak checks pass."]
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        return [f"cannot read final milestone manifest: {exc}"]
    if not isinstance(data, dict) or data.get("schema_version") != 1:
        return ["manifest.schema_version must be 1"]

    commit = data.get("commit")
    if not isinstance(commit, str) or not HEX_40.fullmatch(commit):
        errors.append("manifest.commit must be a 40-character commit SHA")
    elif expected_commit and commit.lower() != expected_commit.lower():
        errors.append("manifest.commit does not match the workflow commit")

    gate_evidence = data.get("gate_evidence")
    if not isinstance(gate_evidence, dict):
        errors.append("manifest.gate_evidence must contain G1-G9")
        gate_evidence = {}
    for gate in REQUIRED_GATES:
        item = gate_evidence.get(gate)
        gate_record = ledger.get("gates", {}).get(gate, {})
        if not isinstance(item, dict):
            errors.append(f"gate_evidence.{gate} is missing")
            continue
        if item.get("run_id") != gate_record.get("run_id"):
            errors.append(f"gate_evidence.{gate}.run_id does not match gates.status")
        verify_file(root, item.get("report"), f"{gate} report", errors)

    systems = data.get("systems")
    if not isinstance(systems, dict):
        errors.append("manifest.systems is missing")
        systems = {}
    for system in REQUIRED_SYSTEMS:
        if systems.get(system) != "PASS":
            errors.append(f"systems.{system} must be PASS")

    terrain = data.get("terrain_mapping")
    if not isinstance(terrain, dict) or terrain.get("status") != "PASS":
        errors.append("terrain_mapping must be PASS")
    else:
        for key, minimum in (("paired_map_edits", 3), ("distinct_visible_outcomes", 2),
                             ("held_out_pairs", 1), ("offline_render_comparisons", 1)):
            value = terrain.get(key)
            if not isinstance(value, int) or isinstance(value, bool) or value < minimum:
                errors.append(f"terrain_mapping.{key} must be >= {minimum}")

    gm1 = data.get("gm1")
    if not isinstance(gm1, dict) or gm1.get("status") != "PASS" or gm1.get("entries") != 512:
        errors.append("gm1 must report PASS for all 512 entries")
    elif not isinstance(gm1.get("compared_pixels"), int) or gm1["compared_pixels"] <= 0 or gm1.get("mismatches") != 0:
        errors.append("gm1 requires compared_pixels > 0 and mismatches = 0")

    fuzz = data.get("fuzz")
    if not isinstance(fuzz, dict) or fuzz.get("status") != "PASS":
        errors.append("fuzz must be PASS")
    else:
        if not isinstance(fuzz.get("cases"), int) or fuzz["cases"] < 10000:
            errors.append("fuzz.cases must be >= 10000")
        if fuzz.get("asan") != "PASS" or fuzz.get("ubsan") != "PASS":
            errors.append("fuzz requires ASAN=PASS and UBSAN=PASS")

    console = data.get("console")
    if not isinstance(console, dict) or console.get("status") != "PASS":
        errors.append("console must contain physical Xbox 360 PASS evidence")
        console = {}
    else:
        for key in ("console_model", "kernel_build", "dashboard_build"):
            if not isinstance(console.get(key), str) or not console[key].strip():
                errors.append(f"console.{key} must be recorded")
        if console.get("mod_type") not in ("Freeboot", "RGH", "JTAG"):
            errors.append("console.mod_type must be Freeboot, RGH or JTAG")
        for key in ("hello_xenos", "freeboot_path", "aurora", "xexmenu",
                    "dashlaunch_default", "controller", "exit_to_dashboard"):
            if console.get(key) != "PASS":
                errors.append(f"console.{key} must be PASS")
        if "1080p" not in console.get("tested_resolutions", []):
            errors.append("console.tested_resolutions must include 1080p")
        hours = console.get("soak_hours")
        if not isinstance(hours, (int, float)) or isinstance(hours, bool) or hours < 8:
            errors.append("console.soak_hours must be >= 8")
        if console.get("soak_errors") != 0 or console.get("crashes") != 0:
            errors.append("console soak requires zero errors and zero crashes")
        files = console.get("evidence_files")
        if not isinstance(files, list) or not files:
            errors.append("console.evidence_files must list hashed screenshots/logs")
        else:
            for index, file_ref in enumerate(files):
                verify_file(root, file_ref, f"console evidence #{index + 1}", errors)

    release = data.get("release")
    if not isinstance(release, dict) or release.get("xex_cmp") != 0:
        errors.append("release.xex_cmp must be 0")
    elif release.get("format") != "F-1-XEX2":
        errors.append("release.format must be F-1-XEX2 while M-GOD is pending/open")
    return errors


def validate_distribution(root: Path, distribution_dir: Path, ledger: dict[str, Any]) -> list[str]:
    """Validate a staged single-ZIP or multi-volume GitHub Release payload."""
    errors: list[str] = []
    dist = distribution_dir if distribution_dir.is_absolute() else root / distribution_dir
    dist = dist.resolve()
    try:
        dist.relative_to(root.resolve())
    except ValueError:
        return ["distribution directory escapes repository root"]

    archive_name = "Stronghold360-XEX2-FreeBoot.zip"
    required = (
        "StrongholdXbox360.xex", "default.xex", "CHANGELOG.md",
        "SHA256SUMS.txt", "RELEASE_ASSET_SHA256.txt",
        "RELEASE_ARCHIVE.json", "RELEASE_NOTES.md",
    )
    for name in required:
        path = dist / name
        if not path.is_file() or path.is_symlink() or path.stat().st_size == 0:
            errors.append(f"staged Release asset is missing or empty: {name}")
    if errors:
        return errors

    try:
        metadata = json.loads((dist / "RELEASE_ARCHIVE.json").read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        return [f"cannot parse RELEASE_ARCHIVE.json: {exc}"]

    if metadata.get("schema_version") != 1 or metadata.get("archive") != archive_name:
        errors.append("RELEASE_ARCHIVE.json does not describe the required XEX2 archive")
        return errors
    split = metadata.get("split")
    parts = metadata.get("parts")
    if not isinstance(split, bool) or not isinstance(parts, list):
        return ["RELEASE_ARCHIVE.json has invalid split/parts fields"]

    part_names = {item.get("name") for item in parts if isinstance(item, dict)}
    expected_asset_inventory = {
        "StrongholdXbox360.xex", "default.xex", "CHANGELOG.md",
        "SHA256SUMS.txt", "RELEASE_ARCHIVE.json",
    }
    if split:
        if not parts or len(part_names) != len(parts):
            errors.append("split Release metadata has no valid, unique volume names")
        expected_asset_inventory.update(part_names)
        if (dist / archive_name).exists():
            errors.append("split Release staging must not publish the reconstructed whole ZIP")
    else:
        if parts:
            errors.append("single-ZIP Release unexpectedly lists volumes")
        expected_asset_inventory.add(archive_name)
        if not (dist / archive_name).is_file():
            errors.append("single-ZIP Release archive is missing")
    if errors:
        return errors

    main_xex = dist / "StrongholdXbox360.xex"
    default_xex = dist / "default.xex"
    if main_xex.read_bytes() != default_xex.read_bytes():
        errors.append("staged StrongholdXbox360.xex and default.xex are not byte-identical")

    inventory = dist / "RELEASE_ASSET_SHA256.txt"
    actual_inventory: set[str] = set()
    for number, line in enumerate(inventory.read_text(encoding="utf-8").splitlines(), 1):
        fields = line.split(None, 1)
        if len(fields) != 2 or not HEX_64.fullmatch(fields[0]):
            errors.append(f"RELEASE_ASSET_SHA256.txt:{number}: malformed SHA-256 row")
            continue
        name = fields[1].lstrip("* ")
        if name in actual_inventory:
            errors.append(f"RELEASE_ASSET_SHA256.txt:{number}: duplicate asset {name}")
            continue
        actual_inventory.add(name)
        target = (dist / name).resolve()
        try:
            target.relative_to(dist)
        except ValueError:
            errors.append(f"Release checksum path escapes staging directory: {name}")
            continue
        if not target.is_file() or target.is_symlink() or sha256_file(target).lower() != fields[0].lower():
            errors.append(f"Release asset checksum mismatch or missing file: {name}")
    if actual_inventory != expected_asset_inventory:
        errors.append("Release asset checksum inventory does not match the ZIP/volume release contents")

    assembled_path = dist / archive_name
    temporary_archive_created = False
    try:
        verifier = root / "tools/release/verify_split_release.py"
        if not verifier.is_file():
            errors.append("split-release verifier is missing")
            return errors
        command = [sys.executable, str(verifier), str(dist), archive_name]
        if split:
            command.extend(["--output", str(assembled_path)])
            temporary_archive_created = True
        result = subprocess.run(command, cwd=root, text=True, capture_output=True, check=False)
        if result.returncode != 0:
            errors.append("split-release reconstruction/ZIP validation failed: " +
                          (result.stderr.strip() or result.stdout.strip()))
            return errors

        # sha256sum.txt includes the original ZIP hash, every part and all
        # separately staged binary/document assets.
        checksum = subprocess.run(
            ["sha256sum", "-c", "SHA256SUMS.txt"],
            cwd=dist, text=True, capture_output=True, check=False,
        )
        if checksum.returncode != 0:
            errors.append("SHA256SUMS.txt validation failed: " +
                          (checksum.stderr.strip() or checksum.stdout.strip()))

        asset_verifier = root / "tools/release/verify_release_assets.py"
        if not asset_verifier.is_file():
            errors.append("Release asset size/hash verifier is missing")
        else:
            result = subprocess.run(
                [sys.executable, str(asset_verifier), str(dist)],
                cwd=root, text=True, capture_output=True, check=False,
            )
            if result.returncode != 0:
                errors.append("Release asset size/hash validation failed: " +
                              (result.stderr.strip() or result.stdout.strip()))
        asset_checksum = subprocess.run(
            ["sha256sum", "-c", "RELEASE_ASSET_SHA256.txt"],
            cwd=dist, text=True, capture_output=True, check=False,
        )
        if asset_checksum.returncode != 0:
            errors.append("RELEASE_ASSET_SHA256.txt validation failed: " +
                          (asset_checksum.stderr.strip() or asset_checksum.stdout.strip()))

        try:
            with zipfile.ZipFile(assembled_path) as archive:
                expected_members = {
                    "Stronghold360/",
                    "Stronghold360/StrongholdXbox360.xex",
                    "Stronghold360/default.xex",
                    "Stronghold360/README.md",
                    "Stronghold360/CHANGELOG.md",
                    "Stronghold360/SHA256SUMS.txt",
                }
                if set(archive.namelist()) != expected_members:
                    errors.append("ZIP contents do not match the legal XEX2-only package contract")
                if archive.testzip() is not None:
                    errors.append("distribution ZIP has a CRC failure")
                for name in ("StrongholdXbox360.xex", "default.xex"):
                    if archive.read("Stronghold360/" + name) != (dist / name).read_bytes():
                        errors.append(f"archive payload differs from staged {name}")
                rows = archive.read("Stronghold360/SHA256SUMS.txt").decode("utf-8").splitlines()
                expected_inner = {
                    "StrongholdXbox360.xex", "default.xex", "README.md", "CHANGELOG.md"
                }
                actual_inner: set[str] = set()
                for number, line in enumerate(rows, 1):
                    fields = line.split(None, 1)
                    if len(fields) != 2 or not HEX_64.fullmatch(fields[0]):
                        errors.append(f"archive SHA256SUMS.txt:{number}: malformed SHA-256 row")
                        continue
                    name = fields[1].lstrip("* ")
                    if name not in expected_inner or name in actual_inner:
                        errors.append(f"archive SHA256SUMS.txt:{number}: unexpected/duplicate path {name}")
                        continue
                    actual_inner.add(name)
                    payload = archive.read("Stronghold360/" + name)
                    if hashlib.sha256(payload).hexdigest().lower() != fields[0].lower():
                        errors.append(f"archive internal SHA-256 mismatch: {name}")
                if actual_inner != expected_inner:
                    errors.append("archive SHA256SUMS.txt does not cover the exact payload/document set")
        except (OSError, zipfile.BadZipFile, KeyError, UnicodeDecodeError) as exc:
            errors.append(f"cannot verify distribution ZIP: {exc}")

        notes = (dist / "RELEASE_NOTES.md").read_text(encoding="utf-8")
        inventory_hash = sha256_file(inventory)
        archive_hash = metadata.get("whole_sha256")
        if inventory_hash not in notes:
            errors.append("RELEASE_NOTES.md does not pin RELEASE_ASSET_SHA256.txt hash")
        if not isinstance(archive_hash, str) or archive_hash not in notes:
            errors.append("RELEASE_NOTES.md does not pin original archive SHA-256")
    except OSError as exc:
        errors.append(f"distribution validation I/O error: {exc}")
    finally:
        if temporary_archive_created:
            assembled_path.unlink(missing_ok=True)

    god = ledger.get("milestones", {}).get("M-GOD", {})
    if isinstance(god, dict) and god.get("status") != "closed":
        if any("god" in path.name.lower() or "00040000" in path.name for path in dist.iterdir()):
            errors.append("GOD asset is forbidden while M-GOD is pending/open")
    return errors

def run_command(command: list[str], cwd: Path) -> None:
    print("+ " + shlex.join(command), flush=True)
    subprocess.run(command, cwd=cwd, check=True)


def run_host_regressions(root: Path) -> None:
    """Rerun the strict C/parser/package tests used by Fast Track."""
    cc = os.environ.get("CC", "gcc")
    with tempfile.TemporaryDirectory(prefix="stronghold-milestones-") as temp:
        work = Path(temp)
        fixture = work / "asset-probe-fixture"
        fixture.mkdir()
        run_command([cc, "-std=c17", "-Wall", "-Wextra", "-Werror", "-Ixbox360",
                     "xbox360/asset_probe.c", "xbox360/tgx_decode.c", "xbox360/gm1_decode.c",
                     "xbox360/map_decode.c", "xbox360/third_party/zlib_blast/blast.c",
                     "xbox360/tests/test_asset_probe.c", "-o", str(work / "test_asset_probe")], root)
        run_command([cc, "-std=c17", "-Wall", "-Wextra", "-Werror", "-Ixbox360",
                     "xbox360/map_directory.c", "xbox360/third_party/zlib_blast/blast.c",
                     "xbox360/tests/test_map_directory.c", "-o", str(work / "test_map_directory")], root)
        run_command([cc, "-std=c17", "-Wall", "-Wextra", "-Werror", "-Ixbox360",
                     "xbox360/map_tiles.c", "xbox360/tests/test_map_tiles.c",
                     "-o", str(work / "test_map_tiles")], root)
        run_command([cc, "-std=c17", "-Wall", "-Wextra", "-Werror", "-Ixbox360",
                     "xbox360/map_directory.c", "xbox360/map_tiles.c",
                     "xbox360/third_party/zlib_blast/blast.c",
                     "xbox360/tools/diff_stronghold_maps.c", "-o", str(work / "diff_stronghold_maps")], root)
        run_command([str(work / "test_asset_probe")], fixture)
        run_command([str(work / "test_map_directory")], root)
        run_command([str(work / "test_map_tiles")], root)
        run_command([sys.executable, "tools/tests/test_map_pair_diff.py",
                     str(work / "diff_stronghold_maps")], root)
        run_command([sys.executable, "tools/tests/test_milestone_runner.py"], root)
        run_command(["bash", "tools/tests/test_distribution_package.sh",
                     "tools/release/package_distribution.sh"], root)
    print("MILESTONE_HOST_REGRESSIONS_PASS", flush=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--manifest", type=Path, default=Path("evidence/final-milestone.json"))
    parser.add_argument("--distribution-dir", type=Path, default=Path("release-assets"))
    parser.add_argument("--report", type=Path, default=Path("build/milestone-runner-report.json"))
    parser.add_argument("--skip-host-tests", action="store_true", help="validation-only mode for unit tests")
    args = parser.parse_args()
    root = args.root.resolve()
    manifest = args.manifest if args.manifest.is_absolute() else root / args.manifest
    report_path = args.report if args.report.is_absolute() else root / args.report
    try:
        ledger = json.loads((root / "gates.status").read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(f"MILESTONE_RUNNER_BLOCKED: cannot read gates.status: {exc}", file=sys.stderr)
        return 2
    errors = validate_ledger(ledger)
    if errors:
        print("MILESTONE_RUNNER_BLOCKED: required gates are not closed", file=sys.stderr)
        for error in errors:
            print(f"- {error}", file=sys.stderr)
        return 2
    errors = validate_manifest(root, manifest, ledger, os.environ.get("GITHUB_SHA"))
    errors.extend(validate_distribution(root, args.distribution_dir, ledger))
    if errors:
        print("MILESTONE_RUNNER_BLOCKED: final evidence manifest/distribution is incomplete or invalid", file=sys.stderr)
        for error in errors:
            print(f"- {error}", file=sys.stderr)
        return 2
    if not args.skip_host_tests:
        try:
            run_host_regressions(root)
        except (OSError, subprocess.CalledProcessError) as exc:
            print(f"MILESTONE_RUNNER_BLOCKED: host regression failed: {exc}", file=sys.stderr)
            return 1
    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text(json.dumps({
        "schema_version": 1, "status": "PASS",
        "commit": os.environ.get("GITHUB_SHA"),
        "closed_gates": list(REQUIRED_GATES),
        "manifest": str(manifest.relative_to(root)),
        "host_regressions": "PASS" if not args.skip_host_tests else "SKIPPED_BY_TEST_OPTION",
        "final_release_authorized": True,
    }, indent=2) + "\n", encoding="utf-8")
    print("MILESTONE_RUNNER_PASS: G1-G9, gameplay, console, fuzz/soak and release evidence verified")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
