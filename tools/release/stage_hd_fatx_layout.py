#!/usr/bin/env python3
"""Build a byte-preserving, FATX-safe Stronghold HD GameData tree.

The game sees original CP1251 Win32 ANSI paths through fatx_paths.tsv; the
physical payload uses ASCII-safe <=37-character names for FATX/.part installs.
All staged payload files are SHA-256 checked against the source before release.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import shutil
import sys
from pathlib import Path, PurePosixPath

ALLOWED = set("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789!#$%&'()-.@[]^_`{}~ ")
MAX_FILE_BYTES = (1 << 32) - 1
FATX_MAX_DIRECTORY_ENTRIES = 4096


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def safe_component(name: str, limit: int) -> bool:
    return 0 < len(name) <= limit and name not in {".", ".."} and all(c in ALLOWED for c in name)


def cp1251_hex(text: str) -> str:
    try:
        return text.encode("cp1251", errors="strict").hex()
    except UnicodeEncodeError as exc:
        raise ValueError(f"logical path is not representable by the guest CP1251 ANSI adapter: {text!r}") from exc


def build_plan(root: Path, max_component: int = 37, max_path: int = 200,
               max_entries_per_directory: int = FATX_MAX_DIRECTORY_ENTRIES) -> list[dict]:
    if not root.is_dir():
        raise ValueError(f"source root is not a directory: {root}")
    if not 1 <= max_entries_per_directory <= FATX_MAX_DIRECTORY_ENTRIES:
        raise ValueError(f"max entries per directory must be 1..{FATX_MAX_DIRECTORY_ENTRIES}")
    paths = sorted(root.rglob("*"), key=lambda p: p.relative_to(root).as_posix().casefold())
    if any(p.is_symlink() for p in paths):
        raise ValueError("source tree contains a symbolic link")
    files = [p for p in paths if p.is_file()]
    siblings: dict[Path, set[str]] = {}
    for path in paths:
        if path != root:
            siblings.setdefault(path.parent, set()).add(path.name.casefold())
    # Runtime reverses full file-path aliases but intentionally does not
    # virtualize directory entries yet. Keep original directory names and fail
    # closed rather than produce an install whose nested paths cannot be opened.
    file_aliases: dict[Path, str] = {}
    file_number = map_number = 0

    def reserve(parent: Path, candidate: str) -> bool:
        used = siblings.setdefault(parent, set())
        key = candidate.casefold()
        if key in used:
            return False
        used.add(key)
        return True

    for directory in (p for p in paths if p.is_dir()):
        if directory != root and not safe_component(directory.name, max_component):
            raise ValueError(
                "FATX staging currently requires original directory names to be "
                f"safe ASCII components (runtime directory aliasing is not enabled): {directory}"
            )

    # FATX counts files and subdirectories in the same per-directory limit.
    # The production limit is 4096; the current 513-file HD gfx directory stays
    # flat. Generic deterministic sharding remains available for larger trees,
    # including directories that already contain retained child directories.
    files_by_parent: dict[Path, list[Path]] = {}
    dirs_by_parent: dict[Path, list[Path]] = {}
    for item in files:
        files_by_parent.setdefault(item.parent, []).append(item)
    for item in (p for p in paths if p.is_dir() and p != root):
        dirs_by_parent.setdefault(item.parent, []).append(item)

    # Reject case-insensitive duplicate source names in one logical directory
    # even when the final shard layout would place them in different folders.
    for parent, parent_files in files_by_parent.items():
        seen_names: set[str] = set()
        for item in parent_files:
            key = item.name.casefold()
            if key in seen_names:
                raise ValueError(
                    f"case-insensitive source filename collision in {parent}: {item.name!r}"
                )
            seen_names.add(key)

    shard_for_file: dict[Path, str] = {}
    for parent, parent_files in sorted(
        files_by_parent.items(),
        key=lambda item: item[0].relative_to(root).as_posix().casefold(),
    ):
        child_dirs = dirs_by_parent.get(parent, [])
        if len(parent_files) + len(child_dirs) <= max_entries_per_directory:
            continue
        # Direct files can be moved into deterministic shard folders while
        # existing child directories (for example fx/music) remain in place.
        # Reject only if the new shard folders plus existing child directories
        # would themselves exceed the parent directory entry limit.
        ordered_files = sorted(
            parent_files,
            key=lambda item: item.relative_to(root).as_posix().casefold(),
        )
        shard_count = (len(ordered_files) + max_entries_per_directory - 1) // max_entries_per_directory
        if len(child_dirs) + shard_count > max_entries_per_directory:
            raise ValueError(
                "FATX directory cannot be sharded without exceeding its parent "
                f"entry limit: {parent} (existing_dirs={len(child_dirs)}, "
                f"required_shards={shard_count})"
            )
        shard_names = []
        for shard_index in range(1, shard_count + 1):
            shard = f"g{shard_index:04d}"
            if not reserve(parent, shard):
                raise ValueError(f"FATX shard directory name collision: {parent / shard}")
            shard_names.append(shard)
        for index, item in enumerate(ordered_files):
            shard_for_file[item] = shard_names[index // max_entries_per_directory]

    for path in files:
        if safe_component(path.name, max_component):
            continue
        extension = path.suffix
        safe_extension = extension if len(extension) <= 8 and all(c in ALLOWED for c in extension) else ""
        while True:
            if extension.casefold() == ".map":
                map_number += 1
                alias = f"m{map_number:05d}.map"
            else:
                file_number += 1
                alias = f"f{file_number:05d}{safe_extension}"
            if len(alias) <= max_component and reserve(path.parent, alias):
                file_aliases[path] = alias
                break

    records = []
    seen_physical: dict[str, str] = {}
    for path in files:
        logical_parts = path.relative_to(root).parts
        physical_parts = list(logical_parts[:-1])
        shard = shard_for_file.get(path)
        if shard is not None:
            physical_parts.append(shard)
        physical_parts.append(file_aliases.get(path, path.name))
        logical = PurePosixPath(*logical_parts).as_posix()
        physical = PurePosixPath(*physical_parts).as_posix()
        if len(physical) > max_path:
            raise ValueError(f"FATX path exceeds {max_path} characters after aliasing: {physical!r}")
        if any(not safe_component(part, max_component) for part in physical_parts):
            raise AssertionError(f"unsafe component survived FATX aliasing: {physical!r}")
        size = path.stat().st_size
        if size > MAX_FILE_BYTES:
            raise ValueError(f"file exceeds FATX 4 GiB-1 limit: {logical}")
        logical_hex = cp1251_hex(logical)
        key = physical.casefold()
        if key in seen_physical:
            raise ValueError(f"case-insensitive physical collision: {seen_physical[key]!r} and {logical!r}")
        seen_physical[key] = logical
        records.append({
            "logical_path": logical,
            "logical_cp1251_hex": logical_hex,
            "physical_path": physical,
            "size_bytes": size,
            "sha256": sha256_file(path),
            "renamed": logical != physical,
            "directory_shard": shard,
        })
    directory_counts: dict[str, int] = {}
    all_physical_directories = set()
    for record in records:
        parts = PurePosixPath(record["physical_path"]).parts
        for index in range(1, len(parts)):
            all_physical_directories.add(PurePosixPath(*parts[:index]).as_posix())
        parent = PurePosixPath(*parts[:-1]).as_posix() if len(parts) > 1 else "."
        directory_counts[parent] = directory_counts.get(parent, 0) + 1
    for directory in all_physical_directories:
        parent = PurePosixPath(directory).parent.as_posix()
        directory_counts[parent] = directory_counts.get(parent, 0) + 1
    overfull = {name: count for name, count in directory_counts.items() if count > max_entries_per_directory}
    if overfull:
        raise ValueError(f"physical FATX directory entry limit exceeded: {overfull}")
    return records


def stage_tree(root: Path, out: Path, records: list[dict], max_component: int, max_path: int,
               max_entries_per_directory: int = FATX_MAX_DIRECTORY_ENTRIES) -> dict:
    out.mkdir(parents=True, exist_ok=False)
    data_root = out / "data"
    data_root.mkdir()
    for index, record in enumerate(records, 1):
        source = root.joinpath(*record["logical_path"].split("/"))
        destination = data_root.joinpath(*record["physical_path"].split("/"))
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, destination)
        if destination.stat().st_size != record["size_bytes"] or sha256_file(destination) != record["sha256"]:
            raise IOError(f"copy/SHA-256 verification failed: {record['logical_path']}")
        if index % 100 == 0 or index == len(records):
            print(f"FATX_COPY {index}/{len(records)} PASS", flush=True)

    # Runtime reads the table as raw bytes. Logical fields are CP1251, physical
    # fields are ASCII; this matches the original PE's ANSI CreateFileA path API.
    table = out / "fatx_paths.tsv"
    with table.open("wb") as stream:
        stream.write(b"# Stronghold HD FATX path map v3; logical fields are CP1251\n")
        stream.write(b"# logical_path<TAB>physical_path<TAB>size_bytes\n")
        for record in records:
            if record["renamed"]:
                stream.write(bytes.fromhex(record["logical_cp1251_hex"]))
                stream.write(b"\t")
                stream.write(record["physical_path"].encode("ascii"))
                stream.write(b"\t")
                stream.write(str(record["size_bytes"]).encode("ascii"))
                stream.write(b"\n")

    renamed = [record for record in records if record["renamed"]]
    # Calculate the final on-disk count including generated shard directories.
    directory_counts: dict[str, int] = {}
    all_physical_directories = set()
    for record in records:
        parts = PurePosixPath(record["physical_path"]).parts
        for index in range(1, len(parts)):
            all_physical_directories.add(PurePosixPath(*parts[:index]).as_posix())
        parent = PurePosixPath(*parts[:-1]).as_posix() if len(parts) > 1 else "."
        directory_counts[parent] = directory_counts.get(parent, 0) + 1
    for directory in all_physical_directories:
        parent = PurePosixPath(directory).parent.as_posix()
        directory_counts[parent] = directory_counts.get(parent, 0) + 1
    max_directory_entries = max(directory_counts.values(), default=0)
    table_bytes = table.stat().st_size
    if table_bytes > 64 * 1024:
        raise ValueError(f"FATX path map exceeds runtime 64 KiB read limit: {table_bytes} bytes")
    shard_groups: dict[str, dict[str, int]] = {}
    for record in records:
        shard = record.get("directory_shard")
        if shard is None:
            continue
        parent = PurePosixPath(record["logical_path"]).parent.as_posix()
        shard_groups.setdefault(parent, {})[shard] = shard_groups.setdefault(parent, {}).get(shard, 0) + 1

    report = {
        "schema": "stronghold_hd_fatx_stage_v3",
        "max_entries_per_directory": max_entries_per_directory,
        "max_observed_directory_entries": max_directory_entries,
        "mapping_file_bytes": table_bytes,
        "directory_shards": {
            parent: [{"directory": shard, "files": count} for shard, count in sorted(groups.items())]
            for parent, groups in sorted(shard_groups.items())
        },
        "max_component_characters": max_component,
        "max_relative_path_characters": max_path,
        "logical_path_encoding": "Windows-1251 (CP1251), matching Win32 ANSI HLE",
        "physical_path_encoding": "ASCII FATX-safe",
        "files": len(records),
        "renamed": len(renamed),
        "maps": sum(Path(r["logical_path"]).suffix.casefold() == ".map" for r in records),
        "renamed_maps": sum(r["renamed"] and Path(r["logical_path"]).suffix.casefold() == ".map" for r in records),
        "payload_bytes": sum(r["size_bytes"] for r in records),
        "payload_bytes_unchanged": True,
        "runtime_path_adapter_required": bool(renamed),
        "mapping_file": "fatx_paths.tsv",
        "files_manifest": records,
    }
    (out / "fatx_manifest.json").write_text(
        json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(
        f"FATX_STAGE_PASS files={len(records)} aliased={len(renamed)} "
        f"maps={report['maps']} renamed_maps={report['renamed_maps']} "
        f"max_dir_entries={max_directory_entries} mapping_bytes={table_bytes} "
        f"bytes={report['payload_bytes']}"
    )
    return report


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--source-root", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--max-component", type=int, default=37)
    parser.add_argument("--max-path", type=int, default=200)
    parser.add_argument("--max-entries-per-directory", type=int, default=FATX_MAX_DIRECTORY_ENTRIES)
    args = parser.parse_args()
    if (not 1 <= args.max_component <= 42 or args.max_path < args.max_component or
            not 1 <= args.max_entries_per_directory <= FATX_MAX_DIRECTORY_ENTRIES):
        parser.error("invalid FATX filename/path/directory-entry limits")
    try:
        root = args.source_root.resolve(strict=True)
        records = build_plan(root, args.max_component, args.max_path, args.max_entries_per_directory)
        stage_tree(root, args.out.resolve(), records, args.max_component, args.max_path, args.max_entries_per_directory)
        return 0
    except (OSError, ValueError) as exc:
        print(f"FATX_STAGE_FAIL: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
