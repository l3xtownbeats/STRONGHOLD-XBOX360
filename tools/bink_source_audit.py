#!/usr/bin/env python3
"""Integrity-check a split RAR BINK archive and report aggregate inventory only."""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from collections import Counter
from pathlib import Path, PurePosixPath

RAR4 = b"Rar!\x1a\x07\x00"
RAR5 = b"Rar!\x1a\x07\x01\x00"
AUDIO = {".wav", ".ogg", ".mp3", ".wma", ".flac", ".raw", ".aud",
         ".bnk", ".wem", ".xma", ".adx", ".mp2"}


def volume_paths(root, prefix):
    pattern = re.compile(rf"^{re.escape(prefix)}\.part([0-9]+)\.rar$", re.I)
    found = []
    for path in root.iterdir():
        match = pattern.match(path.name)
        if match and path.is_file():
            found.append((int(match.group(1)), path))
    found.sort(key=lambda item: item[0])
    numbers = [number for number, _ in found]
    if numbers != list(range(1, len(numbers) + 1)):
        raise ValueError(f"volume sequence invalid: {numbers}")
    if not found:
        raise ValueError("no split RAR volumes found")
    return [path for _, path in found]


def hashes(path):
    size = path.stat().st_size
    sha256, blob = hashlib.sha256(), hashlib.sha1()
    blob.update(b"blob " + str(size).encode("ascii") + b"\0")
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            sha256.update(chunk)
            blob.update(chunk)
    return {"name": path.name, "bytes": size, "sha256": sha256.hexdigest(),
            "git_blob_sha1": blob.hexdigest()}


def parse_listing(text):
    entries, current, started = [], {}, False

    def flush():
        name, size = current.get("Path"), current.get("Size")
        if name and size is not None and current.get("Folder") != "+":
            try:
                entries.append((name, int(size)))
            except ValueError:
                pass
        current.clear()

    for line in text.splitlines():
        value = line.strip()
        if not started:
            if value.startswith("----------"):
                started = True
            continue
        if not value:
            flush()
        elif " = " in line:
            key, item = line.split(" = ", 1)
            current[key.strip()] = item.strip()
    flush()
    return entries


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--directory", type=Path, default=Path("."))
    ap.add_argument("--prefix", default="binks")
    ap.add_argument("--expected-parts", type=int, default=0)
    ap.add_argument("--expected-total-bytes", type=int, default=0)
    ap.add_argument("--require-bik", action="store_true")
    ap.add_argument("--output", type=Path, default=Path("bink-source-audit.json"))
    args = ap.parse_args()

    report = {
        "schema_version": 1, "revision": os.getenv("GITHUB_SHA"),
        "policy": "no extraction; internal member names suppressed",
        "status": "FAIL", "format": "UNKNOWN", "volume_count": 0,
        "total_volume_bytes": 0, "volumes": [], "archive_test": "NOT_RUN",
        "inventory_test": "NOT_RUN", "inventory": None, "errors": []
    }
    try:
        volumes = volume_paths(args.directory.resolve(strict=True), args.prefix)
        report["volume_count"] = len(volumes)
        records = [hashes(path) for path in volumes]
        report["volumes"] = records
        total = sum(item["bytes"] for item in records)
        report["total_volume_bytes"] = total

        if args.expected_parts and len(volumes) != args.expected_parts:
            report["errors"].append(
                f"expected {args.expected_parts} volumes, found {len(volumes)}")
        if args.expected_total_bytes and total != args.expected_total_bytes:
            report["errors"].append(
                f"expected {args.expected_total_bytes} bytes, found {total}")

        with volumes[0].open("rb") as stream:
            signature = stream.read(8)
        if signature.startswith(RAR5):
            report["format"] = "RAR5"
        elif signature.startswith(RAR4):
            report["format"] = "RAR4"
        else:
            report["errors"].append("unrecognized RAR signature")

        seven_zip = shutil.which("7zz") or shutil.which("7z")
        if not seven_zip:
            report["archive_test"] = "TOOL_MISSING"
            report["errors"].append("7-Zip executable not found")
        else:
            test = subprocess.run(
                [seven_zip, "t", "-y", "-bd", "-bb0", str(volumes[0])],
                capture_output=True, text=True, errors="replace", timeout=600)
            report["archive_test"] = "PASS" if test.returncode == 0 else "FAIL"
            if test.returncode == 0:
                listing = subprocess.run(
                    [seven_zip, "l", "-slt", "-sccUTF-8", str(volumes[0])],
                    capture_output=True, text=True, errors="replace", timeout=600)
                if listing.returncode == 0:
                    entries = parse_listing(listing.stdout)
                    counts, files, unpacked = Counter(), 0, 0
                    bik_files = bik_bytes = audio_files = audio_bytes = 0
                    for name, size in entries:
                        ext = PurePosixPath(name.replace("\\", "/")).suffix.lower()
                        counts[ext or "[no_extension]"] += 1
                        files += 1
                        unpacked += size
                        if ext == ".bik":
                            bik_files += 1
                            bik_bytes += size
                        if ext in AUDIO:
                            audio_files += 1
                            audio_bytes += size
                    report["inventory"] = {
                        "files": files, "unpacked_bytes": unpacked,
                        "extension_counts": dict(sorted(counts.items())),
                        "bik_files": bik_files, "bik_bytes": bik_bytes,
                        "audio_files": audio_files, "audio_bytes": audio_bytes
                    }
                    report["inventory_test"] = "PASS"
                    if args.require_bik and bik_files == 0:
                        report["errors"].append("valid archive contains no .bik members")
                else:
                    report["inventory_test"] = "FAIL"
                    report["errors"].append(
                        f"7-Zip listing failed with exit code {listing.returncode}")
            else:
                report["errors"].append(
                    f"7-Zip integrity test failed with exit code {test.returncode}")

        report["status"] = "PASS" if (
            report["format"] in ("RAR4", "RAR5")
            and report["archive_test"] == "PASS"
            and report["inventory_test"] == "PASS"
            and not report["errors"]
            and (not args.require_bik or report["inventory"]["bik_files"] > 0)
        ) else "FAIL"
    except (OSError, ValueError, subprocess.TimeoutExpired) as exc:
        report["errors"].append(str(exc))

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n",
                           encoding="utf-8")
    summary = {key: report[key] for key in (
        "status", "format", "volume_count", "total_volume_bytes",
        "archive_test", "inventory_test", "inventory", "errors")}
    print(json.dumps(summary, sort_keys=True))
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
