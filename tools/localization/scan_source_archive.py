#!/usr/bin/env python3
"""Scan a local Stronghold source archive with ClamAV and write a SHA-bound report."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def scan_archive(archive: Path, output: Path, timeout: int) -> dict[str, object]:
    if archive.is_symlink() or not archive.is_file():
        raise ValueError("source archive must be a regular non-symlink file")
    scanner = shutil.which("clamscan")
    if scanner is None:
        raise RuntimeError("ClamAV clamscan is unavailable; do not extract or use this archive yet")
    output = output.absolute()
    if output.exists() or output.is_symlink():
        raise ValueError(f"refusing to overwrite scan report: {output}")
    archive_sha_before = sha256_file(archive)
    version = subprocess.run(
        [scanner, "--version"], capture_output=True, text=True,
        timeout=min(timeout, 30), check=False,
    )
    if version.returncode != 0 or not version.stdout.strip():
        raise RuntimeError(f"cannot identify ClamAV scanner: {version.stderr.strip()}")
    command = [
        scanner,
        "--no-summary",
        "--max-filesize=200M",
        "--max-scansize=1G",
        "--max-files=200000",
        "--max-recursion=20",
        str(archive.resolve(strict=True)),
    ]
    result = subprocess.run(
        command, capture_output=True, text=True, timeout=timeout, check=False,
    )
    archive_sha_after = sha256_file(archive)
    if archive_sha_after != archive_sha_before:
        raise RuntimeError("source archive changed while it was being scanned")
    output_lines = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    warnings = [
        line for line in (result.stdout + "\n" + result.stderr).splitlines()
        if "WARNING" in line.upper() or "ERROR" in line.upper()
    ]
    matching_clean = any(
        line.endswith(": OK") and Path(line[:-4]).name == archive.name
        for line in output_lines
    )
    if result.returncode != 0 or not matching_clean or warnings:
        raise RuntimeError(
            "ClamAV did not produce an unambiguous clean result: "
            f"exit={result.returncode}; stdout={result.stdout[-1200:]!r}; "
            f"stderr={result.stderr[-1200:]!r}"
        )
    report: dict[str, object] = {
        "schema_version": 1,
        "scanner": "ClamAV",
        "scanner_version": version.stdout.strip(),
        "scanned_at_utc": datetime.now(timezone.utc).isoformat(),
        "source_archive_name": archive.name,
        "source_archive_size_bytes": archive.stat().st_size,
        "source_archive_sha256": archive_sha_before,
        "scan_exit_code": result.returncode,
        "scan_result": "CLEAN",
        "scan_line": next(line for line in output_lines if line.endswith(": OK")),
        "archive_limits": {
            "max_file_size": "200M",
            "max_scan_size": "1G",
            "max_files": 200000,
            "max_recursion": 20,
        },
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix=f".{output.name}.", dir=output.parent)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as stream:
            json.dump(report, stream, indent=2, sort_keys=True, ensure_ascii=False)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, output)
    except BaseException:
        try:
            os.unlink(temporary)
        except OSError:
            pass
        raise
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-archive", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--timeout", type=int, default=600)
    args = parser.parse_args()
    if args.timeout < 1:
        parser.error("--timeout must be positive")
    try:
        report = scan_archive(args.source_archive, args.output, args.timeout)
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        print(f"ARCHIVE_SCAN_FAIL: {error}", file=sys.stderr)
        return 2
    print(
        "ARCHIVE_SCAN_PASS "
        f"sha256={report['source_archive_sha256']} "
        f"scanner_version={report['scanner_version']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
