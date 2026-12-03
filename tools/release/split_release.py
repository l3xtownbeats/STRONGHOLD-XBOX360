#!/usr/bin/env python3
"""Create GitHub-safe ZIP volumes when an archive exceeds 1900 MiB."""
from __future__ import annotations
import argparse, hashlib, json, os, shutil, tempfile
from pathlib import Path

DEFAULT_CHUNK_BYTES = 1900 * 1024 * 1024
READ_BLOCK_BYTES = 8 * 1024 * 1024
MAX_PARTS = 676

def part_suffix(index: int) -> str:
    if index < 0 or index >= MAX_PARTS:
        raise ValueError(f"archive requires more than {MAX_PARTS} volumes")
    return chr(ord("a") + index // 26) + chr(ord("a") + index % 26)

def hash_file(path: Path):
    digest, size = hashlib.sha256(), 0
    with path.open("rb") as source:
        while True:
            block = source.read(READ_BLOCK_BYTES)
            if not block:
                break
            digest.update(block)
            size += len(block)
    return digest.hexdigest(), size

def atomic_text(path: Path, content: str):
    fd, temp_name = tempfile.mkstemp(prefix=path.name + ".", suffix=".tmp", dir=path.parent)
    temp = Path(temp_name)
    try:
        with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as target:
            target.write(content)
            target.flush()
            os.fsync(target.fileno())
        os.replace(temp, path)
    except Exception:
        temp.unlink(missing_ok=True)
        raise

def split_archive(source: Path, output_dir: Path, chunk_bytes: int):
    if not source.is_file() or source.is_symlink():
        raise ValueError(f"archive must be a regular file: {source}")
    if chunk_bytes < 1 or chunk_bytes > DEFAULT_CHUNK_BYTES:
        raise ValueError(f"chunk size must be 1..{DEFAULT_CHUNK_BYTES} bytes")
    output_dir.mkdir(parents=True, exist_ok=True)
    archive_name = source.name
    published_archive = output_dir / archive_name
    if source.resolve() == published_archive.resolve():
        raise ValueError("use a staging path outside output_dir as the source archive")

    for stale in output_dir.glob(archive_name + ".part-*"):
        if stale.is_file() or stale.is_symlink():
            stale.unlink()
    published_archive.unlink(missing_ok=True)

    original_size = source.stat().st_size
    parts, part_hashes = [], []
    whole = hashlib.sha256()

    if original_size <= chunk_bytes:
        whole_sha, read_size = hash_file(source)
        if read_size != original_size or source.stat().st_size != original_size:
            raise OSError("source archive changed while hashing")
        shutil.copyfile(source, published_archive)
        split = False
    else:
        split, remaining, index = True, original_size, 0
        with source.open("rb") as stream:
            while remaining:
                amount = min(chunk_bytes, remaining)
                name = archive_name + ".part-" + part_suffix(index)
                target = output_dir / name
                fd, temp_name = tempfile.mkstemp(prefix=name + ".", suffix=".tmp", dir=output_dir)
                temp, part_digest, written = Path(temp_name), hashlib.sha256(), 0
                try:
                    with os.fdopen(fd, "wb") as dest:
                        while written < amount:
                            block = stream.read(min(READ_BLOCK_BYTES, amount - written))
                            if not block:
                                raise OSError(f"unexpected EOF while writing {name}")
                            dest.write(block)
                            part_digest.update(block)
                            whole.update(block)
                            written += len(block)
                        dest.flush()
                        os.fsync(dest.fileno())
                    os.replace(temp, target)
                except Exception:
                    temp.unlink(missing_ok=True)
                    target.unlink(missing_ok=True)
                    raise
                digest = part_digest.hexdigest()
                parts.append({"name": name, "size_bytes": written, "sha256": digest})
                part_hashes.append((digest, name))
                remaining -= written
                index += 1
            if stream.read(1):
                raise OSError("source archive grew while splitting")
        if source.stat().st_size != original_size:
            raise OSError("source archive changed while splitting")
        whole_sha = whole.hexdigest()

    metadata = {
        "schema_version": 1,
        "archive": archive_name,
        "size_bytes": original_size,
        "split_threshold_bytes": chunk_bytes,
        "split": split,
        "whole_sha256": whole_sha,
        "parts": parts,
    }
    atomic_text(output_dir / "RELEASE_ARCHIVE.json", json.dumps(metadata, indent=2) + "\n")
    lines = [f"{whole_sha}  {archive_name}"]
    lines.extend(f"{digest}  {name}" for digest, name in part_hashes)
    atomic_text(output_dir / "SHA256SUMS.txt", "\n".join(lines) + "\n")

    print(f"SPLIT_RELEASE_PASS split={str(split).lower()} size_bytes={original_size} parts={len(parts)} whole_sha256={whole_sha}")
    for item in parts:
        print(f"PART {item['name']} {item['size_bytes']} {item['sha256']}")
    return metadata

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output_dir", type=Path)
    parser.add_argument("--chunk-bytes", type=int,
        default=int(os.environ.get("STRONGHOLD_RELEASE_SPLIT_CHUNK_BYTES", DEFAULT_CHUNK_BYTES)))
    args = parser.parse_args()
    try:
        split_archive(args.archive.resolve(), args.output_dir.resolve(), args.chunk_bytes)
    except (OSError, ValueError, json.JSONDecodeError) as error:
        parser.exit(1, f"FAIL: {error}\n")

if __name__ == "__main__":
    main()
