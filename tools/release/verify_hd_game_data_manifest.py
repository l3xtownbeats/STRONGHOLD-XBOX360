#!/usr/bin/env python3
"""Verify the complete staged Stronghold HD GameData tree before Aurora packaging."""
from __future__ import annotations
import argparse, hashlib, json
from pathlib import Path, PurePosixPath

HD_EXE_BYTES = 2_787_616
HD_EXE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
CORE_DIRS = ("gm", "gfx", "gfx8", "maps", "help", "fx", "binks")
CORE_FILES = ("sh.tex", "stronghold.mlb")

def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()

def safe_relative(value: str) -> PurePosixPath:
    rel = PurePosixPath(value.replace("\\", "/"))
    if rel.is_absolute() or not rel.parts or any(p in ("", ".", "..") for p in rel.parts):
        raise ValueError(f"unsafe target path: {value!r}")
    return rel

def verify(data_root: Path, manifest_path: Path) -> dict:
    if data_root.is_symlink():
        raise ValueError("GameData root must not be a symlink")
    root = data_root.resolve(strict=True)
    if not root.is_dir():
        raise ValueError("GameData root must be a real directory")
    if manifest_path.is_symlink() or not manifest_path.is_file():
        raise ValueError("full GameData manifest missing or symlinked")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest.get("schema") != "stronghold_hd_full_game_data_manifest_v1":
        raise ValueError("unsupported GameData manifest schema")
    if manifest.get("source_edition") != "Stronghold HD 1.11":
        raise ValueError("source edition is not pinned to Stronghold HD 1.11")
    executable = manifest.get("source_executable", {})
    if (executable.get("bytes") != HD_EXE_BYTES or
            executable.get("sha256") != HD_EXE_SHA256 or
            executable.get("staged_as") != "Stronghold.exe.bin"):
        raise ValueError("source executable identity is not the pinned HD 1.11 PE32")
    if manifest.get("required_core_directories") != list(CORE_DIRS):
        raise ValueError("required core directory list changed")
    if manifest.get("required_core_files") != list(CORE_FILES):
        raise ValueError("required core file list changed")
    for name in CORE_DIRS:
        path = root / name
        if path.is_symlink() or not path.is_dir():
            raise ValueError(f"required core directory missing or invalid: {name}")
    for name in CORE_FILES:
        path = root / name
        if path.is_symlink() or not path.is_file():
            raise ValueError(f"required core file missing or invalid: {name}")
    exe_path = root / "Stronghold.exe.bin"
    if exe_path.is_symlink() or not exe_path.is_file():
        raise ValueError("pinned PE32 Stronghold.exe.bin missing")
    if exe_path.stat().st_size != HD_EXE_BYTES or sha256_file(exe_path) != HD_EXE_SHA256:
        raise ValueError("staged Stronghold.exe.bin hash/size mismatch")

    forbidden = [p for p in root.rglob("*") if p.is_file() and p.suffix.casefold() in
                 {".exe", ".dll", ".sys", ".ocx", ".com", ".xex", ".xbe", ".elf", ".so"}]
    if forbidden:
        raise ValueError(f"Windows/foreign executable payload is forbidden in GameData: {forbidden[0]}")

    assets = manifest.get("assets")
    if not isinstance(assets, list) or not assets:
        raise ValueError("manifest asset inventory is empty")
    seen: set[str] = set()
    total_bytes = 0
    for item in assets:
        path_text = item.get("target_path")
        if not isinstance(path_text, str):
            raise ValueError("asset record missing target_path")
        rel = safe_relative(path_text)
        key = rel.as_posix().casefold()
        if key in seen:
            raise ValueError(f"case-insensitive duplicate manifest path: {path_text}")
        seen.add(key)
        size, digest = item.get("size_bytes"), item.get("sha256")
        if not isinstance(size, int) or size < 0:
            raise ValueError(f"invalid asset size: {path_text}")
        if (not isinstance(digest, str) or len(digest) != 64 or
                any(c not in "0123456789abcdef" for c in digest)):
            raise ValueError(f"invalid asset SHA-256: {path_text}")
        path = root.joinpath(*rel.parts)
        if path.is_symlink() or not path.is_file():
            raise ValueError(f"staged asset missing or symlinked: {path_text}")
        if path.stat().st_size != size:
            raise ValueError(f"staged asset size mismatch: {path_text}")
        if sha256_file(path) != digest:
            raise ValueError(f"staged asset SHA-256 mismatch: {path_text}")
        total_bytes += size
    if "Stronghold.exe.bin" not in {x["target_path"] for x in assets}:
        raise ValueError("manifest does not include the original Stronghold PE32")
    summary = manifest.get("summary", {})
    if summary.get("files") != len(assets) or summary.get("bytes") != total_bytes:
        raise ValueError("manifest summary does not match the verified asset inventory")
    return {"files": len(assets), "bytes": total_bytes}

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data_root", type=Path)
    parser.add_argument("manifest", nargs="?", type=Path)
    args = parser.parse_args()
    manifest = args.manifest or (args.data_root / "HD_GAME_DATA_SHA256.json")
    try:
        result = verify(args.data_root, manifest)
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        parser.exit(1, f"HD_FULL_GAME_DATA_MANIFEST_FAIL: {error}\\n")
    print(f"HD_FULL_GAME_DATA_MANIFEST_PASS files={result['files']} bytes={result['bytes']}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
