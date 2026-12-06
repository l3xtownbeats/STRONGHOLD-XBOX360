#!/usr/bin/env python3
"""Verify volume checksums, reconstruct the ZIP and test its CRC before publication."""
from __future__ import annotations
import argparse, hashlib, json, re, tempfile, zipfile
from pathlib import Path

READ_BLOCK_BYTES = 8 * 1024 * 1024
MAX_PART_BYTES = 1900 * 1024 * 1024
LINE_RE = re.compile(r"^([0-9a-f]{64})  (\S+)$")

def read_manifest(path: Path):
    records = {}
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line:
            continue
        match = LINE_RE.fullmatch(line)
        if not match:
            raise ValueError(f"invalid SHA256SUMS line {number}")
        digest, name = match.groups()
        if Path(name).name != name or name in (".", "..") or "\\" in name:
            raise ValueError(f"unsafe filename in manifest line {number}")
        if name in records:
            raise ValueError(f"duplicate manifest entry: {name}")
        records[name] = digest
    return records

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

def suffix_for(index: int):
    if index < 0 or index >= 676:
        raise ValueError("more than 676 release volumes are not supported")
    return chr(ord("a") + index // 26) + chr(ord("a") + index % 26)

def test_zip(path: Path, require_title_xex: bool = False):
    try:
        with zipfile.ZipFile(path, "r") as archive:
            corrupt = archive.testzip()
            if corrupt is not None:
                raise ValueError(f"ZIP CRC failure in member {corrupt}")
            if require_title_xex:
                xex_entries = [
                    item.filename for item in archive.infolist()
                    if item.filename.lower().endswith(".xex")
                ]
                if xex_entries != ["StrongholdHD/StrongholdHD.xex"]:
                    raise ValueError(
                        "F-1 ZIP must contain exactly one executable at "
                        "StrongholdHD/StrongholdHD.xex; found " + repr(xex_entries)
                    )
    except (OSError, zipfile.BadZipFile) as error:
        raise ValueError(f"invalid reconstructed ZIP: {error}") from error

def verify(directory: Path, archive_name: str, manifest_name: str, metadata_name: str, output: Path | None):
    if Path(archive_name).name != archive_name or not archive_name.endswith(".zip"):
        raise ValueError("archive_name must be a plain .zip filename")
    manifest = read_manifest(directory / manifest_name)
    metadata = json.loads((directory / metadata_name).read_text(encoding="utf-8"))
    if metadata.get("schema_version") != 1 or metadata.get("archive") != archive_name:
        raise ValueError("RELEASE_ARCHIVE.json does not describe the requested archive")
    expected_whole, expected_size = metadata.get("whole_sha256"), metadata.get("size_bytes")
    if not isinstance(expected_whole, str) or not re.fullmatch(r"[0-9a-f]{64}", expected_whole):
        raise ValueError("invalid whole-archive SHA-256 in metadata")
    if manifest.get(archive_name) != expected_whole:
        raise ValueError("whole-archive SHA-256 differs between metadata and SHA256SUMS.txt")
    if not isinstance(expected_size, int) or expected_size < 0:
        raise ValueError("invalid archive size")
    require_title_xex = archive_name in {
        "StrongholdHD-XEX2-FreeBoot.zip",
        "StrongholdHD-DIAG-pre-N.zip",
    }
    records = metadata.get("parts")
    if not isinstance(records, list):
        raise ValueError("RELEASE_ARCHIVE.json parts must be an array")

    if not metadata.get("split"):
        if records:
            raise ValueError("non-split archive unexpectedly lists volumes")
        archive_path = directory / archive_name
        actual_sha, actual_size = hash_file(archive_path)
        if actual_sha != expected_whole or actual_size != expected_size:
            raise ValueError("single ZIP size or SHA-256 mismatch")
        test_zip(archive_path, require_title_xex=require_title_xex)
        print(f"SPLIT_VERIFY_PASS mode=single archive={archive_name} sha256={actual_sha}")
        return

    if not records:
        raise ValueError("split archive has no volumes")
    if (directory / archive_name).exists():
        raise ValueError("split package must not also publish the whole ZIP asset")
    declared = []
    for index, item in enumerate(records):
        if not isinstance(item, dict):
            raise ValueError("invalid volume record")
        name = archive_name + ".part-" + suffix_for(index)
        if item.get("name") != name:
            raise ValueError(f"non-contiguous volume name: {item.get('name')!r}")
        digest, size = item.get("sha256"), item.get("size_bytes")
        if not isinstance(digest, str) or not re.fullmatch(r"[0-9a-f]{64}", digest):
            raise ValueError(f"invalid volume SHA-256: {name}")
        if not isinstance(size, int) or size <= 0 or size > MAX_PART_BYTES:
            raise ValueError(f"invalid volume size: {name}")
        if manifest.get(name) != digest:
            raise ValueError(f"volume SHA-256 missing/inconsistent: {name}")
        declared.append((directory / name, digest, size))
    actual_parts = sorted(p for p in directory.glob(archive_name + ".part-*") if p.is_file())
    if [p.name for p in actual_parts] != [p[0].name for p in declared]:
        raise ValueError("actual release volumes differ from RELEASE_ARCHIVE.json")
    if any(size != declared[0][2] for _, _, size in declared[:-1]):
        raise ValueError("all non-final volumes must have identical size")
    if sum(size for _, _, size in declared) != expected_size:
        raise ValueError("volume sizes do not equal original ZIP size")

    temporary_directory = None
    if output is None:
        temporary_directory = tempfile.TemporaryDirectory(prefix="stronghold-release-verify-")
        assembled = Path(temporary_directory.name) / archive_name
    else:
        assembled = output.resolve()
        assembled.parent.mkdir(parents=True, exist_ok=True)
        if assembled in [p.resolve() for p, _, _ in declared]:
            raise ValueError("output path collides with a volume")

    try:
        whole = hashlib.sha256()
        try:
            with assembled.open("wb") as target:
                for part_path, expected_part_sha, expected_part_size in declared:
                    part_digest, part_size = hashlib.sha256(), 0
                    with part_path.open("rb") as source:
                        while True:
                            block = source.read(READ_BLOCK_BYTES)
                            if not block:
                                break
                            part_digest.update(block)
                            whole.update(block)
                            target.write(block)
                            part_size += len(block)
                    if part_size != expected_part_size or part_digest.hexdigest() != expected_part_sha:
                        raise ValueError(f"volume size or SHA-256 mismatch: {part_path.name}")
                target.flush()
        except Exception:
            assembled.unlink(missing_ok=True)
            raise
        actual_whole = whole.hexdigest()
        if actual_whole != expected_whole:
            raise ValueError("reconstructed archive SHA-256 mismatch")
        if assembled.stat().st_size != expected_size:
            raise ValueError("reconstructed archive size mismatch")
        test_zip(assembled, require_title_xex=require_title_xex)
        print(f"SPLIT_VERIFY_PASS mode=reconstructed parts={len(declared)} archive={archive_name} sha256={actual_whole}")
    finally:
        if temporary_directory is not None:
            temporary_directory.cleanup()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("archive_name")
    parser.add_argument("--manifest", default="SHA256SUMS.txt")
    parser.add_argument("--metadata", default="RELEASE_ARCHIVE.json")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    try:
        verify(args.directory.resolve(), args.archive_name, args.manifest, args.metadata, args.output)
    except (OSError, ValueError, json.JSONDecodeError) as error:
        parser.exit(1, f"FAIL: {error}\n")

if __name__ == "__main__":
    main()
