#!/usr/bin/env python3
"""Stage original Stronghold HD 1.11 data byte-for-byte into an Aurora GameData folder.

The PE32 is renamed Stronghold.exe.bin for the experimental loader. Windows DLLs
and executables are excluded because the Xbox XEX supplies native replacements.
No Stronghold 2001 or Definitive Edition files are substituted.
"""
from __future__ import annotations
import argparse, hashlib, json, shutil
from collections import Counter
from pathlib import Path, PurePosixPath

HD_EXE_BYTES = 2_787_616
HD_EXE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
CORE_DIRS = ("gm", "gfx", "gfx8", "maps", "help", "fx", "binks")
CORE_FILES = ("sh.tex", "stronghold.mlb")
EXCLUDED = {".exe", ".dll", ".sys", ".ocx", ".com"}

def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()

def safe_relative(value: str) -> PurePosixPath:
    rel = PurePosixPath(value.replace("\\", "/"))
    if rel.is_absolute() or not rel.parts or any(p in ("", ".", "..") for p in rel.parts):
        raise ValueError(f"unsafe relative path: {value!r}")
    return rel

def require_member(root: Path, name: str, directory: bool) -> Path:
    matches = [p for p in root.iterdir() if p.name.casefold() == name.casefold()]
    if len(matches) != 1:
        raise ValueError(f"expected exactly one source entry named {name}, found {len(matches)}")
    path = matches[0]
    if path.is_symlink() or (not path.is_dir() if directory else not path.is_file()):
        raise ValueError(f"required source entry has wrong type: {path}")
    return path

def stage(source_root: Path, data_root: Path, dry_run: bool = False) -> dict:
    if source_root.is_symlink():
        raise ValueError("source-root must not be a symlink")
    source_root = source_root.resolve(strict=True)
    if not source_root.is_dir():
        raise ValueError("source-root must be a real directory")
    if data_root.exists() and data_root.is_symlink():
        raise ValueError("data-root must not be a symlink")
    data_root = data_root.resolve()
    if source_root == data_root or source_root in data_root.parents or data_root in source_root.parents:
        raise ValueError("source-root and data-root must be disjoint")
    source_exe = require_member(source_root, "Stronghold.exe", False)
    if source_exe.stat().st_size != HD_EXE_BYTES or sha256_file(source_exe) != HD_EXE_SHA256:
        raise ValueError("Stronghold.exe does not match pinned original HD 1.11 PE32")
    for name in CORE_DIRS:
        require_member(source_root, name, True)
    for name in CORE_FILES:
        require_member(source_root, name, False)
    symlinks = [p for p in source_root.rglob("*") if p.is_symlink()]
    if symlinks:
        raise ValueError(f"source tree contains symlink: {symlinks[0]}")

    candidates = sorted((p for p in source_root.rglob("*") if p.is_file()),
                        key=lambda p: p.relative_to(source_root).as_posix().casefold())
    records, excluded = [], []
    seen, extensions, total = set(), Counter(), 0
    for source in candidates:
        relative = safe_relative(source.relative_to(source_root).as_posix())
        if source == source_exe:
            target_rel = PurePosixPath("Stronghold.exe.bin")
        elif source.suffix.casefold() in EXCLUDED:
            excluded.append(relative.as_posix())
            continue
        else:
            target_rel = relative
        key = target_rel.as_posix().casefold()
        if key in seen:
            raise ValueError(f"case-insensitive destination collision: {target_rel}")
        seen.add(key)
        size = source.stat().st_size
        digest = sha256_file(source)
        target = data_root.joinpath(*target_rel.parts)
        if target.exists():
            if target.is_symlink() or not target.is_file() or target.stat().st_size != size or sha256_file(target) != digest:
                raise ValueError(f"refusing to overwrite different destination: {target_rel}")
            state = "already_verified"
        else:
            state = "dry_run" if dry_run else "copied"
            if not dry_run:
                target.parent.mkdir(parents=True, exist_ok=True)
                temporary = target.with_name(target.name + ".stronghold-stage-tmp")
                try:
                    shutil.copyfile(source, temporary)
                    if temporary.stat().st_size != size or sha256_file(temporary) != digest:
                        raise ValueError(f"post-copy SHA-256 mismatch: {target_rel}")
                    temporary.replace(target)
                finally:
                    if temporary.exists():
                        temporary.unlink()
        records.append({
            "source_path": relative.as_posix(), "target_path": target_rel.as_posix(),
            "size_bytes": size, "sha256": digest, "status": state,
            "role": "original_hd_executable" if source == source_exe else "original_hd_resource"
        })
        extensions[source.suffix.casefold() or "<no-extension>"] += 1
        total += size
    if not dry_run:
        for name in CORE_DIRS:
            (data_root / name).mkdir(parents=True, exist_ok=True)
        for name in CORE_FILES:
            if not (data_root / name).is_file():
                raise ValueError(f"required core file was not staged: {name}")
        if not (data_root / "Stronghold.exe.bin").is_file():
            raise ValueError("pinned Stronghold.exe.bin was not staged")
    return {"assets": records, "files": len(records), "bytes": total,
            "excluded": sorted(excluded, key=str.casefold),
            "extensions": dict(sorted(extensions.items()))}

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--data-root", type=Path, required=True)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    try:
        result = stage(args.source_root, args.data_root, args.dry_run)
        manifest = {
            "schema": "stronghold_hd_full_game_data_manifest_v1",
            "source_edition": "Stronghold HD 1.11",
            "source_executable": {"bytes": HD_EXE_BYTES, "sha256": HD_EXE_SHA256,
                                  "staged_as": "Stronghold.exe.bin"},
            "staging_policy": "byte-identical; preserve relative paths; do not re-encode or flatten",
            "required_core_directories": list(CORE_DIRS),
            "required_core_files": list(CORE_FILES),
            "summary": {
                "files": result["files"], "bytes": result["bytes"],
                "copied": sum(x["status"] == "copied" for x in result["assets"]),
                "already_verified": sum(x["status"] == "already_verified" for x in result["assets"]),
                "extension_counts": result["extensions"],
            },
            "excluded_windows_binaries": result["excluded"],
            "assets": result["assets"],
            "notes": [
                "The original HD data files are staged byte-for-byte; Windows PE executables and DLL/driver modules are excluded.",
                "Stronghold.exe is retained as Stronghold.exe.bin for the experimental PE32 loader, not claimed as a working game engine.",
                "All HD MAP files are catalogued by the runtime; campaign-to-map relationships and unverified MAP section semantics are not inferred.",
                "GM1/TGX/MAP validation does not itself prove every resource is used by gameplay.",
                "Expanded HD source inventory contains 1,933 WAV, 41 music RAW and 95 BIK files; all found files are copied unchanged.",
                "The HD PE references 45 distinct RAW names and 221 distinct BIK names: four RAW names are absent, and the supplied BIK set is 95/221. This source gap is not filled by renaming or synthesizing assets.",
                "A separate 21-volume HD VIDEO set contains 174 WebM/VP8 clips; it is supplementary, not a BIK replacement, and is not copied into runtime GameData.",
                "Xbox Miles RAW/WAV and Bink audio/video playback support remains incomplete and unverified.",
                "No Stronghold 2001 or Definitive Edition resources are substituted into this HD tree.",
            ],
        }
        if not args.dry_run:
            args.data_root.mkdir(parents=True, exist_ok=True)
            manifest_path = args.data_root / "HD_GAME_DATA_SHA256.json"
            manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
            sums_path = args.data_root / "HD_GAME_DATA_SHA256SUMS.txt"
            with sums_path.open("w", encoding="utf-8", newline="\n") as stream:
                for item in result["assets"]:
                    stream.write(f"{item['sha256']}  {item['target_path']}\n")
                stream.write(f"{sha256_file(manifest_path)}  {manifest_path.name}\n")
        print(f"HD_FULL_GAME_DATA_STAGE_{'DRY_RUN' if args.dry_run else 'PASS'} files={result['files']} bytes={result['bytes']} extensions={len(result['extensions'])} excluded_windows_binaries={len(result['excluded'])}")
        print("CORE_DIRS=" + "/".join(CORE_DIRS))
        print("CORE_FILES=" + ",".join(CORE_FILES))
        if not args.dry_run:
            print(f"MANIFEST={args.data_root / 'HD_GAME_DATA_SHA256.json'}")
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        parser.exit(1, f"HD_FULL_GAME_DATA_STAGE_FAIL: {error}\n")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
