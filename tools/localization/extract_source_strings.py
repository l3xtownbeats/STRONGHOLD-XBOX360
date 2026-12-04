#!/usr/bin/env python3
"""Extract real Stronghold 2001 sh.tex/stronghold.mlb strings to a private RU template.

The source archive must have a matching clean ClamAV report. Outputs contain
copyrighted source strings: keep them local, out of Git and out of CI artifacts.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import struct
import sys
import tempfile
from pathlib import Path
from typing import Any

MAX_SOURCE_FILE_BYTES = 8 * 1024 * 1024
TEX_HEADER_BYTES = 1000
TEX_OFFSET_COUNT = 250
TEX_SECTION_COUNT = 249
MLB_RECORD_HEADER_BYTES = 18


class CatalogError(ValueError):
    """Malformed source file or provenance record."""


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def read_source_file(path: Path) -> bytes:
    if path.is_symlink() or not path.is_file():
        raise CatalogError(f"source file is missing or symlinked: {path}")
    size = path.stat().st_size
    if size == 0 or size > MAX_SOURCE_FILE_BYTES:
        raise CatalogError(f"source file size outside 1..8 MiB: {path} ({size})")
    return path.read_bytes()


def validate_scan_report(archive: Path, report_path: Path) -> dict[str, Any]:
    if archive.is_symlink() or not archive.is_file():
        raise CatalogError("source archive must be a regular non-symlink file")
    if report_path.is_symlink() or not report_path.is_file():
        raise CatalogError("matching clean ClamAV scan report is required")
    report = json.loads(report_path.read_text(encoding="utf-8"))
    if report.get("schema_version") != 1 or report.get("scanner") != "ClamAV":
        raise CatalogError("unsupported archive scan report")
    if report.get("scan_result") != "CLEAN" or report.get("scan_exit_code") != 0:
        raise CatalogError("source archive scan report is not CLEAN")
    actual = sha256_file(archive)
    if report.get("source_archive_sha256") != actual:
        raise CatalogError("scan report SHA-256 does not match the supplied source archive")
    if report.get("source_archive_size_bytes") != archive.stat().st_size:
        raise CatalogError("scan report archive size does not match source archive")
    if not str(report.get("scanner_version", "")).strip():
        raise CatalogError("scan report has no scanner version")
    return report


def decode_utf16le(raw: bytes, context: str) -> str:
    if len(raw) & 1:
        raise CatalogError(f"odd UTF-16LE byte count at {context}")
    try:
        text = raw.decode("utf-16le", errors="strict")
    except UnicodeDecodeError as error:
        raise CatalogError(f"invalid UTF-16LE at {context}: {error}") from error
    if "\x00" in text:
        raise CatalogError(f"embedded NUL in decoded text at {context}")
    return text



def decode_tex_text(raw: bytes, context: str) -> tuple[str, str]:
    """Decode UTF-16LE TEX or HD CP1251 widened into 16-bit little-endian words."""
    if len(raw) & 1:
        raise CatalogError(f"odd TEX byte count at {context}")

    widened = all(raw[index + 1] == 0 for index in range(0, len(raw), 2))
    if widened:
        try:
            text = bytes(raw[index] for index in range(0, len(raw), 2)).decode(
                "cp1251", errors="strict"
            )
        except UnicodeDecodeError as error:
            raise CatalogError(
                f"invalid CP1251-widened TEX at {context}: {error}"
            ) from error
        if "\x00" in text:
            raise CatalogError(f"embedded NUL in decoded TEX at {context}")
        return text, "cp1251-widened"

    return decode_utf16le(raw, context), "utf-16le"

def tex_key(section: int, index: int) -> int:
    if not 0 <= section < 249 or not 0 <= index <= 0xFFFF:
        raise CatalogError(f"TEX key outside supported range: section={section} index={index}")
    return (1 << 24) | (section << 16) | index


def mlb_key(index: int) -> int:
    if not 0 <= index <= 0xFFFF:
        raise CatalogError(f"MLB index outside supported range: {index}")
    return (2 << 24) | index


def parse_tex(data: bytes) -> list[dict[str, Any]]:
    if len(data) < TEX_HEADER_BYTES:
        raise CatalogError("sh.tex is shorter than its 1000-byte offset table")
    offsets = struct.unpack_from("<250I", data, 0)
    maximum_units = (len(data) - TEX_HEADER_BYTES) // 2
    previous = 0
    for index, offset in enumerate(offsets):
        if offset < previous:
            raise CatalogError(f"sh.tex offsets are not monotonic at slot {index}")
        if offset > maximum_units:
            raise CatalogError(f"sh.tex offset {index} exceeds file bounds")
        previous = offset

    entries: list[dict[str, Any]] = []
    for section in range(TEX_SECTION_COUNT):
        start = TEX_HEADER_BYTES + offsets[section] * 2
        raw_end = TEX_HEADER_BYTES + offsets[section + 1] * 2
        if raw_end < start or raw_end > len(data):
            raise CatalogError(f"sh.tex section {section} range is invalid")
        # Sourcehold/TexEdit record layout: UTF-16LE NUL string, then one
        # extra UTF-16 word; TexEdit adds a further 6-byte section separator.
        # The pinned Sourcehold reader stops new records 9 bytes before raw_end.
        section_limit = raw_end - 9 if raw_end - start >= 9 else start
        cursor = start
        index = 0
        while cursor < section_limit:
            record_start = cursor
            scan = cursor
            terminated = False
            while scan + 2 <= raw_end:
                unit = data[scan] | (data[scan + 1] << 8)
                scan += 2
                if unit == 0:
                    terminated = True
                    break
            if not terminated:
                raise CatalogError(
                    f"sh.tex section {section} string {index} has no UTF-16 NUL terminator"
                )
            text, text_encoding = decode_tex_text(
                data[record_start:scan - 2],
                f"sh.tex section={section} index={index}",
            )
            next_cursor = record_start + (scan - record_start) + 2
            if next_cursor > raw_end:
                raise CatalogError(
                    f"sh.tex section {section} string {index} overruns the section"
                )
            if text:
                entries.append({
                    "key": tex_key(section, index),
                    "kind": "tex",
                    "section": section,
                    "index": index,
                    "encoding": text_encoding,
                    "source_text": text,
                    "source_sha256": sha256_bytes(text.encode("utf-8")),
                })
            cursor = next_cursor
            index += 1
            if index > 0x10000:
                raise CatalogError(f"too many strings in sh.tex section {section}")
    return entries


def parse_mlb(data: bytes) -> list[dict[str, Any]]:
    if len(data) < 2:
        raise CatalogError("stronghold.mlb is shorter than its record count")
    count = struct.unpack_from("<H", data, 0)[0]
    if count > (len(data) - 2) // MLB_RECORD_HEADER_BYTES:
        raise CatalogError("stronghold.mlb record count exceeds file bounds")
    cursor = 2
    entries: list[dict[str, Any]] = []
    for index in range(count):
        if cursor + MLB_RECORD_HEADER_BYTES > len(data):
            raise CatalogError(f"stronghold.mlb record {index} header is truncated")
        # Sourcehold MlbFile: 3 DWORD metadata, one WORD metadata, DWORD UTF-16
        # code-unit count, then exactly that many UTF-16LE code units.
        length_units = struct.unpack_from("<I", data, cursor + 14)[0]
        cursor += MLB_RECORD_HEADER_BYTES
        byte_count = length_units * 2
        if byte_count > len(data) - cursor:
            raise CatalogError(f"stronghold.mlb record {index} text overruns file")
        text = decode_utf16le(data[cursor:cursor + byte_count],
                              f"stronghold.mlb index={index}")
        cursor += byte_count
        if text:
            entries.append({
                "key": mlb_key(index),
                "kind": "mlb",
                "section": 0,
                "index": index,
                "source_text": text,
                "source_sha256": sha256_bytes(text.encode("utf-8")),
            })
    if cursor != len(data) and any(data[cursor:]):
        raise CatalogError("stronghold.mlb has non-zero trailing bytes")
    return entries


def write_json_atomic(path: Path, value: Any) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists() or path.is_symlink():
        raise CatalogError(f"refusing to overwrite output: {path}")
    descriptor, temporary = tempfile.mkstemp(prefix=f".{path.name}.", dir=path.parent)
    try:
        with os.fdopen(descriptor, "w", encoding="utf-8") as stream:
            json.dump(value, stream, ensure_ascii=False, indent=2, sort_keys=True)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
    except BaseException:
        try:
            os.unlink(temporary)
        except OSError:
            pass
        raise


def extract(data_root: Path, archive: Path, scan_report_path: Path,
            output_dir: Path, source_label: str, source_provenance: str) -> dict[str, Any]:
    if data_root.is_symlink() or not data_root.is_dir():
        raise CatalogError("data root must be a regular non-symlink directory")
    if not source_label.strip() or not source_provenance.strip():
        raise CatalogError("source edition and provenance must be non-empty")
    report = validate_scan_report(archive, scan_report_path)
    tex_path = data_root / "sh.tex"
    mlb_path = data_root / "stronghold.mlb"
    tex_data = read_source_file(tex_path)
    mlb_data = read_source_file(mlb_path)
    tex_entries = parse_tex(tex_data)
    mlb_entries = parse_mlb(mlb_data)

    root_manifest = {
        "sh.tex": sha256_bytes(tex_data),
        "stronghold.mlb": sha256_bytes(mlb_data),
    }
    root_manifest_sha = sha256_bytes(
        json.dumps(root_manifest, sort_keys=True, separators=(",", ":")).encode("utf-8")
    )
    metadata = {
        "schema_version": 1,
        "source_label": source_label,
        "source_provenance": source_provenance,
        "source_archive_sha256": report["source_archive_sha256"],
        "source_archive_scan": {
            "scanner": report["scanner"],
            "scanner_version": report["scanner_version"],
            "scan_result": report["scan_result"],
            "scan_report_sha256": sha256_file(scan_report_path),
        },
        "source_file_sha256": root_manifest,
        "source_text_manifest_sha256": root_manifest_sha,
        "key_scheme": {
            "tex": "0x01SSIIII: kind=1, section=SS, string-index=IIII",
            "mlb": "0x02IIIII: kind=2, mission-description-index=IIIII",
        },
        "sourcehold_reference": {
            "repository": "sourcehold/Sourcehold",
            "license": "MIT",
            "tex_parser": "src/Parsers/TexFile.cpp",
            "mlb_parser": "src/Parsers/MlbFile.cpp",
        },
    }
    tex_catalog = {**metadata, "source_file": "sh.tex", "entries": tex_entries}
    mlb_catalog = {**metadata, "source_file": "stronghold.mlb", "entries": mlb_entries}
    all_entries = sorted(tex_entries + mlb_entries, key=lambda item: item["key"])
    template = {
        **metadata,
        "language": "ru",
        "translation_status": "UNTRANSLATED_TEMPLATE",
        "entries": [
            {
                "key": item["key"],
                "kind": item["kind"],
                "section": item["section"],
                "index": item["index"],
                "source_text": item["source_text"],
                "source_sha256": item["source_sha256"],
                "translation": "",
            }
            for item in all_entries
        ],
    }
    if output_dir.exists() or output_dir.is_symlink():
        raise CatalogError(f"output directory already exists: {output_dir}")
    output_dir.mkdir(parents=True)
    write_json_atomic(output_dir / "sh_tex.source.json", tex_catalog)
    write_json_atomic(output_dir / "stronghold_mlb.source.json", mlb_catalog)
    write_json_atomic(output_dir / "ru.translation-template.json", template)
    return {
        "tex_strings": len(tex_entries),
        "mlb_strings": len(mlb_entries),
        "total_strings": len(all_entries),
        "source_text_manifest_sha256": root_manifest_sha,
        "archive_sha256": report["source_archive_sha256"],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data-root", type=Path, required=True)
    parser.add_argument("--source-archive", type=Path, required=True)
    parser.add_argument("--scan-report", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--source-label", required=True)
    parser.add_argument("--source-provenance", required=True)
    args = parser.parse_args()
    try:
        result = extract(
            args.data_root, args.source_archive, args.scan_report,
            args.output_dir, args.source_label, args.source_provenance,
        )
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"STRING_EXTRACT_FAIL: {error}", file=sys.stderr)
        return 2
    print(
        "STRING_EXTRACT_PASS "
        f"tex={result['tex_strings']} mlb={result['mlb_strings']} "
        f"total={result['total_strings']} "
        f"source_text_manifest_sha256={result['source_text_manifest_sha256']}"
    )
    print("OUTPUTS_CONTAIN_PROPRIETARY_TEXT=TRUE; KEEP_LOCAL_ONLY")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
