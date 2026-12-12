#!/usr/bin/env python3
"""Stage the complete original Stronghold HD App_Executables tree for Xbox 360.

All game/resource files are copied byte-for-byte. The original PE32 is retained
as GameData/Stronghold.exe.bin for the experimental recompiler. Windows EXE/DLL
files are inventoried but excluded from the console GameData directory.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import shutil
from collections import Counter
from pathlib import Path, PurePosixPath
from typing import Any

HD_EXE_BYTES = 2_787_616
HD_EXE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
REQUIRED_DIRS = ("gm", "gfx", "gfx8", "maps", "help")
REQUIRED_FILES = ("sh.tex", "stronghold.mlb")
MINIMUM_COUNTS = {"map": 104, "gm1": 180, "tgx": 527}
PC_BINARY_SUFFIXES = {".exe", ".dll", ".xbe", ".xex", ".elf", ".so"}
MANIFEST_NAME = "HD_GAMEDATA_MANIFEST.json"
SUMS_NAME = "HD_GAMEDATA_SHA256SUMS.txt"


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def safe_relative_path(value: str) -> PurePosixPath:
    rel = PurePosixPath(value)
    if rel.is_absolute() or not rel.parts or any(p in ("", ".", "..") for p in rel.parts):
        raise ValueError(f"unsafe relative asset path: {value!r}")
    return rel


def source_inventory(
    source: Path, executable_path: Path | None = None
) -> tuple[list[Path], dict[str, int], Path]:
    if not source.is_dir() or source.is_symlink():
        raise ValueError("original HD data source must be a real directory")
    source = source.resolve(strict=True)
    entries = sorted(source.rglob("*"), key=lambda p: p.as_posix().casefold())
    symlinks = [p for p in entries if p.is_symlink()]
    if symlinks:
        raise ValueError(f"source tree contains symlinks: {symlinks[:5]}")
    files = [p for p in entries if p.is_file()]
    for name in REQUIRED_DIRS:
        folder = source / name
        if not folder.is_dir() or folder.is_symlink():
            raise ValueError(f"required HD resource directory missing: {name}")
        if not any(p.is_file() for p in folder.rglob("*")):
            raise ValueError(f"required HD resource directory is empty: {name}")
    for name in REQUIRED_FILES:
        file_path = source / name
        if not file_path.is_file() or file_path.is_symlink() or file_path.stat().st_size == 0:
            raise ValueError(f"required HD table missing or empty: {name}")

    exe = executable_path if executable_path is not None else source / "Stronghold.exe"
    if exe.is_symlink() or not exe.is_file():
        raise ValueError("the exact original Stronghold.exe is missing or symlinked")
    exe = exe.resolve(strict=True)
    if exe.stat().st_size != HD_EXE_BYTES or sha256_file(exe) != HD_EXE_SHA256:
        raise ValueError("Stronghold.exe does not match the locked HD 1.11 PE32 identity")

    counts = Counter(p.suffix.casefold().lstrip(".") for p in files if p.resolve() != exe)
    for extension, minimum in MINIMUM_COUNTS.items():
        if counts[extension] < minimum:
            raise ValueError(
                f"HD source corpus is incomplete: expected at least {minimum} .{extension} "
                f"files, found {counts[extension]}"
            )
    return files, dict(sorted(counts.items())), exe


def stage_gamedata(
    source: Path, destination: Path, executable_path: Path | None = None
) -> dict[str, Any]:
    source = source.resolve(strict=True)
    destination = destination.resolve()
    if destination == source or source in destination.parents or destination in source.parents:
        raise ValueError("source and destination trees must be disjoint")
    files, source_counts, exe = source_inventory(source, executable_path)
    destination.mkdir(parents=True, exist_ok=True)

    records: list[dict[str, Any]] = []
    excluded: list[dict[str, Any]] = []
    for source_file in files:
        if source_file.resolve() == exe:
            continue
        relative = source_file.relative_to(source)
        source_hash = sha256_file(source_file)
        size = source_file.stat().st_size
        if source_file.suffix.casefold() in PC_BINARY_SUFFIXES:
            excluded.append({
                "path": relative.as_posix(),
                "size_bytes": size,
                "sha256": source_hash,
                "reason": "WINDOWS_EXECUTABLE_OR_DLL_NOT_A_CONSOLE_MODULE",
            })
            continue
        else:
            target_relative = safe_relative_path(relative.as_posix())
            action = "COPY_ORIGINAL_BYTES"

        target = destination.joinpath(*target_relative.parts)
        if target.exists() or target.is_symlink():
            raise ValueError(f"destination collision: {target_relative.as_posix()}")
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source_file, target)
        if target.stat().st_size != size or sha256_file(target) != source_hash:
            raise ValueError(f"post-copy SHA-256/size mismatch: {target_relative.as_posix()}")
        records.append({
            "path": target_relative.as_posix(),
            "size_bytes": size,
            "sha256": source_hash,
            "action": action,
        })

    # The expanded HD archive stores the PE32 beside data/, not inside it.
    # Preserve the exact original image as recompiler input, not as an EXE.
    exe_hash = sha256_file(exe)
    exe_size = exe.stat().st_size
    exe_target = destination / "Stronghold.exe.bin"
    if exe_target.exists() or exe_target.is_symlink():
        raise ValueError("destination collision: Stronghold.exe.bin")
    shutil.copyfile(exe, exe_target)
    if exe_target.stat().st_size != exe_size or sha256_file(exe_target) != exe_hash:
        raise ValueError("post-copy SHA-256/size mismatch: Stronghold.exe.bin")
    records.append({
        "path": "Stronghold.exe.bin",
        "size_bytes": exe_size,
        "sha256": exe_hash,
        "action": "PRESERVE_ORIGINAL_PE32_AS_DATA",
    })

    records.sort(key=lambda item: item["path"].casefold())
    staged_counts = Counter(
        PurePosixPath(item["path"]).suffix.casefold().lstrip(".")
        for item in records
    )
    if not any(item["path"] == "Stronghold.exe.bin" for item in records):
        raise ValueError("original PE32 data image was not staged")

    manifest = {
        "schema": "stronghold_hd_gamedata_manifest_v1",
        "source": "owner-authorized 23-volume Stronghold HD 1.11 archive",
        "source_executable": {
            "path": "Stronghold.exe",
            "size_bytes": HD_EXE_BYTES,
            "sha256": HD_EXE_SHA256,
        },
        "policy": "copy original HD resource bytes unchanged; do not re-encode or flatten",
        "required_directories": list(REQUIRED_DIRS),
        "required_tables": list(REQUIRED_FILES),
        "source_extension_counts": source_counts,
        "staged_extension_counts": dict(sorted(staged_counts.items())),
        "staged_file_count": len(records),
        "staged_bytes": sum(item["size_bytes"] for item in records),
        "excluded_pc_binary_count": len(excluded),
        "excluded_pc_binaries": excluded,
        "files": records,
        "runtime_boundary": (
            "Complete resource staging is not proof that all game systems, codecs, "
            "campaign logic or mission progression are implemented."
        ),
    }
    manifest_path = destination / MANIFEST_NAME
    manifest_path.write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    sums_path = destination / SUMS_NAME
    with sums_path.open("w", encoding="utf-8", newline="\n") as stream:
        for item in records:
            stream.write(f"{item['sha256']}  {item['path']}\n")
        stream.write(f"{sha256_file(manifest_path)}  {MANIFEST_NAME}\n")

    verify_gamedata_manifest(destination, manifest_path)
    return manifest


def verify_gamedata_manifest(data_root: Path, manifest_path: Path | None = None) -> dict[str, Any]:
    root = data_root.resolve(strict=True)
    manifest_file = manifest_path or (root / MANIFEST_NAME)
    if manifest_file.is_symlink() or not manifest_file.is_file():
        raise ValueError("HD GameData manifest missing or symlinked")
    manifest = json.loads(manifest_file.read_text(encoding="utf-8"))
    if manifest.get("schema") != "stronghold_hd_gamedata_manifest_v1":
        raise ValueError("unsupported HD GameData manifest schema")
    exe = manifest.get("source_executable", {})
    if exe.get("size_bytes") != HD_EXE_BYTES or exe.get("sha256") != HD_EXE_SHA256:
        raise ValueError("manifest is not pinned to the original Stronghold HD 1.11 PE32")
    for name in REQUIRED_DIRS:
        folder = root / name
        if not folder.is_dir() or folder.is_symlink():
            raise ValueError(f"staged GameData directory missing: {name}")
    for name in REQUIRED_FILES:
        target = root / name
        if not target.is_file() or target.is_symlink() or target.stat().st_size == 0:
            raise ValueError(f"staged GameData table missing: {name}")

    assets = manifest.get("files")
    if not isinstance(assets, list) or not assets:
        raise ValueError("empty GameData manifest file list")
    seen: set[str] = set()
    total = 0
    counts = Counter()
    for item in assets:
        rel = safe_relative_path(item.get("path", ""))
        key = rel.as_posix().casefold()
        if key in seen:
            raise ValueError(f"duplicate manifest path: {rel}")
        seen.add(key)
        path = root.joinpath(*rel.parts)
        if path.is_symlink() or not path.is_file():
            raise ValueError(f"staged GameData file missing or symlinked: {rel}")
        size = item.get("size_bytes")
        digest = item.get("sha256")
        if not isinstance(size, int) or size < 0 or path.stat().st_size != size:
            raise ValueError(f"staged GameData size mismatch: {rel}")
        if not isinstance(digest, str) or sha256_file(path) != digest:
            raise ValueError(f"staged GameData SHA-256 mismatch: {rel}")
        counts[rel.suffix.casefold().lstrip(".")] += 1
        total += size

    if "stronghold.exe.bin" not in seen:
        raise ValueError("staged GameData does not retain the exact source PE32 data image")
    for extension, minimum in MINIMUM_COUNTS.items():
        if counts[extension] < minimum:
            raise ValueError(f"staged GameData is missing .{extension} resources")
    for path in root.rglob("*"):
        if path.is_symlink():
            raise ValueError(f"symlink in staged GameData: {path.relative_to(root)}")
        if path.is_file() and path.suffix.casefold() in PC_BINARY_SUFFIXES:
            raise ValueError(f"Windows/console executable leaked into GameData: {path.relative_to(root)}")

    summary = {
        "files": len(assets),
        "bytes": total,
        "maps": counts["map"],
        "gm1": counts["gm1"],
        "tgx": counts["tgx"],
        "pc_binaries_excluded": int(manifest.get("excluded_pc_binary_count", -1)),
    }
    if manifest.get("staged_file_count") != summary["files"] or manifest.get("staged_bytes") != summary["bytes"]:
        raise ValueError("manifest staged_file_count/staged_bytes do not match payload")
    return summary


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True, help="original Stronghold HD data/ directory")
    parser.add_argument("--executable", type=Path, help="original sibling Stronghold.exe; defaults to <source>/Stronghold.exe")
    parser.add_argument("--destination", type=Path, required=True, help="StrongholdHD/GameData directory")
    parser.add_argument("--verify-only", action="store_true", help="verify an existing GameData tree")
    args = parser.parse_args()
    try:
        if args.verify_only:
            result = verify_gamedata_manifest(args.destination)
        else:
            manifest = stage_gamedata(args.source, args.destination, args.executable)
            # stage_gamedata has already run the full SHA-256 verifier. Build
            # the CLI summary from that verified manifest instead of treating
            # the manifest itself as the verifier's summary object.
            counts = manifest["staged_extension_counts"]
            result = {
                "files": manifest["staged_file_count"],
                "bytes": manifest["staged_bytes"],
                "maps": counts.get("map", 0),
                "gm1": counts.get("gm1", 0),
                "tgx": counts.get("tgx", 0),
                "pc_binaries_excluded": manifest["excluded_pc_binary_count"],
            }
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        parser.exit(1, f"HD_GAMEDATA_FAIL: {error}\n")
    print(
        "HD_GAMEDATA_" + ("VERIFY_PASS" if args.verify_only else "STAGE_PASS") +
        f" files={result['files']} bytes={result['bytes']} maps={result['maps']} "
        f"gm1={result['gm1']} tgx={result['tgx']} "
        f"pc_binaries_excluded={result['pc_binaries_excluded']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
