#!/usr/bin/env python3
"""Extract and curate the real Stronghold 2001 sh.tex strings for a private RU build.

The source archive and SHA256SUMS manifest must be verified independently.
Only sh.tex is parsed here. stronghold.mlb remains opaque until its complete
record-boundary model is proven against the original game.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import struct
import sys
import tempfile
from pathlib import Path

HEADER_BYTES = 1000
OFFSET_COUNT = 250
SECTION_COUNT = 249
MAX_SOURCE_BYTES = 8 * 1024 * 1024
SOURCEHOLD_COMMIT = "779cc325103148eb85f1ae16790c196d50d5059e"


class ExtractError(ValueError):
    """Invalid source manifest or malformed Stronghold TEX data."""


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def read_manifest(path: Path, expected_sha256: str) -> dict[str, str]:
    if path.is_symlink() or not path.is_file():
        raise ExtractError("SHA256SUMS.txt must be a regular non-symlink file")
    raw = path.read_bytes()
    if sha256_bytes(raw) != expected_sha256:
        raise ExtractError("SHA256SUMS.txt manifest digest mismatch")
    result: dict[str, str] = {}
    for line_number, line in enumerate(raw.decode("utf-8", errors="strict").splitlines(), 1):
        match = re.fullmatch(r"([0-9a-f]{64})  (.+)", line)
        if match is None:
            raise ExtractError(f"malformed SHA256SUMS line {line_number}")
        digest, relative = match.groups()
        if relative in result:
            raise ExtractError(f"duplicate manifest path: {relative}")
        result[relative] = digest
    if not result:
        raise ExtractError("source manifest is empty")
    return result


def read_verified_source(root: Path, relative: str, manifest: dict[str, str]) -> tuple[bytes, str]:
    candidate = root / relative
    if candidate.is_symlink() or not candidate.is_file():
        raise ExtractError(f"source is missing, non-regular or symlinked: {relative}")
    resolved = candidate.resolve(strict=True)
    if not resolved.is_relative_to(root):
        raise ExtractError(f"source escaped the locked root: {relative}")
    expected = manifest.get(relative)
    if expected is None:
        raise ExtractError(f"source is not covered by SHA256SUMS.txt: {relative}")
    size = candidate.stat().st_size
    if size <= 0 or size > MAX_SOURCE_BYTES:
        raise ExtractError(f"{relative} size outside 1..8 MiB: {size}")
    raw = candidate.read_bytes()
    actual = sha256_bytes(raw)
    if actual != expected:
        raise ExtractError(f"source SHA-256 mismatch: {relative}")
    return raw, actual


def tex_key(section: int, index: int) -> int:
    if not 0 <= section < SECTION_COUNT or not 0 <= index <= 0xFFFF:
        raise ExtractError(f"TEX key outside supported range: section={section} index={index}")
    return 0x01000000 | (section << 16) | index


def _is_cyrillic(character: str) -> bool:
    codepoint = ord(character)
    return (0x0400 <= codepoint <= 0x052F) or (0xA640 <= codepoint <= 0xA69F)


def _decode_cp1251_widened(text: str) -> str:
    # The selected HD sh.tex stores legacy CP1251 bytes in 16-bit LE words.
    # Python's initial UTF-16LE decode therefore yields U+00xx code points;
    # map those low-byte values back through Windows-1251 before cataloguing.
    return "".join(
        bytes((ord(character),)).decode("cp1251", errors="replace")
        if ord(character) <= 0xFF else character
        for character in text
    )


def _classify_and_decode_source_texts(rows: list[dict[str, object]]) -> str:
    native_records = 0
    cp1251_records = 0
    cp1251_units = 0
    for row in rows:
        raw = str(row["source_text"])
        native_hit = any(_is_cyrillic(character) for character in raw)
        cp1251_hit = False
        for character in raw:
            value = ord(character)
            if value <= 0xFF and _is_cyrillic(
                bytes((value,)).decode("cp1251", errors="replace")
            ):
                cp1251_hit = True
                cp1251_units += 1
        native_records += int(native_hit)
        cp1251_records += int(cp1251_hit)

    # Keep this threshold aligned with game/tex_reader.c. Prefer native Unicode
    # unless the whole file strongly exhibits the audited widened-CP1251 profile.
    if cp1251_records >= 8 and cp1251_units >= 32 and cp1251_records > native_records * 4:
        for row in rows:
            decoded = _decode_cp1251_widened(str(row["source_text"]))
            row["source_text"] = decoded
            row["source_sha256"] = sha256_bytes(decoded.encode("utf-8", errors="strict"))
        return "CP1251_WIDENED"
    return "UTF16LE"


def curated_ru(source_text: str) -> tuple[str, str]:
    if source_text == "Free text line":
        return "Свободная строка", "curated_placeholder"
    if source_text.startswith("(Extra drunk messages)"):
        # This is an editorial instruction, not player-facing copy. Preserve
        # it as unresolved so extraction fails closed until its actual consumer
        # is inspected and the key is either removed or given approved UI text.
        return source_text, "unresolved_translator_note"
    if source_text in {
        "Copyright FireFly Studios, 2001",
        "Game Spy Arcade",
        "Gamespy",
        "XXXX",
    }:
        return source_text, "preserved_brand_or_placeholder"
    return source_text, "original_russian_source"


def parse_tex(data: bytes) -> tuple[list[dict[str, object]], int, str]:
    if len(data) < HEADER_BYTES:
        raise ExtractError("sh.tex is shorter than its 1000-byte offset table")
    offsets = struct.unpack_from("<250I", data, 0)
    max_units = (len(data) - HEADER_BYTES) // 2
    previous = 0
    for index, offset in enumerate(offsets):
        if offset < previous or offset > max_units:
            raise ExtractError(f"sh.tex offset {index} is non-monotonic or out of bounds")
        previous = offset

    rows: list[dict[str, object]] = []
    total_slots = 0
    for section in range(SECTION_COUNT):
        start = HEADER_BYTES + offsets[section] * 2
        raw_end = HEADER_BYTES + offsets[section + 1] * 2
        if raw_end < start or raw_end > len(data):
            raise ExtractError(f"sh.tex section {section} range is outside the file")
        section_end = raw_end - 9 if raw_end - start >= 9 else start
        cursor = start
        string_index = 0
        while cursor < section_end:
            scan = cursor
            while scan + 2 <= raw_end and data[scan:scan + 2] != b"\0\0":
                scan += 2
            if scan + 2 > raw_end:
                raise ExtractError(
                    f"unterminated UTF-16LE string at section={section} index={string_index}"
                )
            try:
                source_text = data[cursor:scan].decode("utf-16le", errors="strict")
            except UnicodeDecodeError as error:
                raise ExtractError(
                    f"invalid UTF-16LE at section={section} index={string_index}: {error}"
                ) from error
            if "\0" in source_text:
                raise ExtractError(
                    f"embedded NUL at section={section} index={string_index}"
                )
            next_cursor = scan + 4  # UTF-16 NUL + extra WORD separator.
            if next_cursor <= cursor or next_cursor > raw_end:
                raise ExtractError(
                    f"invalid string boundary at section={section} index={string_index}"
                )
            if source_text:
                key = tex_key(section, string_index)
                source_bytes = source_text.encode("utf-8", errors="strict")
                translation, reason = curated_ru(source_text)
                rows.append({
                    "key": key,
                    "kind": "tex",
                    "section": section,
                    "index": string_index,
                    "source_text": source_text,
                    "source_sha256": sha256_bytes(source_bytes),
                    "translation": translation,
                    "translation_reason": reason,
                })
            cursor = next_cursor
            string_index += 1
            total_slots += 1
            if string_index > 0xFFFF:
                raise ExtractError(f"too many strings in TEX section {section}")
    source_encoding = _classify_and_decode_source_texts(rows)
    return rows, total_slots, source_encoding


def atomic_json(path: Path, value: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists() or path.is_symlink():
        raise ExtractError(f"refusing to overwrite output: {path}")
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


def extract(args: argparse.Namespace) -> dict[str, object]:
    if args.data_root.is_symlink() or not args.data_root.is_dir():
        raise ExtractError("--data-root must be a regular non-symlink directory")
    root = args.data_root.resolve(strict=True)
    if not args.source_label.strip() or not args.source_provenance.strip():
        raise ExtractError("source edition label and immutable provenance are required")
    archive = args.source_archive
    if archive.is_symlink() or not archive.is_file():
        raise ExtractError("source archive must be a regular non-symlink file")
    archive_sha = sha256_file(archive)
    if archive_sha != args.source_archive_sha256:
        raise ExtractError("source archive SHA-256 mismatch")

    manifest_path = args.manifest
    if manifest_path.is_symlink() or not manifest_path.is_file():
        raise ExtractError("source manifest must be a regular non-symlink file")
    if not manifest_path.resolve(strict=True).is_relative_to(root):
        raise ExtractError("source manifest must reside inside --data-root")
    manifest = read_manifest(manifest_path, args.manifest_sha256)
    tex_data, tex_sha = read_verified_source(root, "sh.tex", manifest)
    rows, slot_count, source_encoding = parse_tex(tex_data)
    if not rows:
        raise ExtractError("sh.tex contains no non-empty strings")
    keys = [int(row["key"]) for row in rows]
    if len(keys) != len(set(keys)):
        raise ExtractError("duplicate TEX localization keys")

    cyrillic_count = sum(
        any("\u0400" <= character <= "\u04FF" for character in str(row["source_text"]))
        for row in rows
    )
    latin_only = [
        row for row in rows
        if not any("\u0400" <= character <= "\u04FF" for character in str(row["source_text"]))
        and any(character.isalpha() for character in str(row["source_text"]))
    ]
    unresolved = [
        row for row in rows
        if str(row["translation_reason"]).startswith("unresolved_")
    ]
    if unresolved:
        first = unresolved[0]
        reason = str(first["translation_reason"])
        raise ExtractError(
            f"{reason} requires manual source-call-site review: "
            f"section={first['section']} index={first['index']} "
            f"key=0x{int(first['key']):08X}"
        )
    untranslated = [
        row for row in latin_only
        if row["translation_reason"] == "original_russian_source"
    ]
    if untranslated:
        first = untranslated[0]
        raise ExtractError(
            f"Latin-only source text requires curation: key=0x{int(first['key']):08X}"
        )

    mlb_path = root / "stronghold.mlb"
    if mlb_path.is_symlink() or not mlb_path.is_file():
        raise ExtractError("original stronghold.mlb is required for provenance, but remains opaque")
    mlb_bytes = mlb_path.stat().st_size
    mlb_sha = manifest.get("stronghold.mlb")
    if mlb_sha is None or sha256_file(mlb_path) != mlb_sha:
        raise ExtractError("stronghold.mlb is absent from or mismatches the source manifest")

    source_files = {"sh.tex": tex_sha, "stronghold.mlb": mlb_sha}
    source_text_manifest_sha = sha256_bytes(
        json.dumps(source_files, sort_keys=True, separators=(",", ":")).encode("utf-8")
    )
    metadata = {
        "schema_version": 1,
        "language": "ru",
        "source_label": args.source_label,
        "source_provenance": args.source_provenance,
        "source_archive_sha256": archive_sha,
        "source_manifest_sha256": args.manifest_sha256,
        "source_file_sha256": source_files,
        "source_text_manifest_sha256": source_text_manifest_sha,
        "sourcehold_reference": {
            "repository": "sourcehold/Sourcehold",
            "commit": SOURCEHOLD_COMMIT,
            "license": "MIT",
            "file": "src/Parsers/TexFile.cpp",
        },
        "mlb": {
            "bytes": mlb_bytes,
            "sha256": mlb_sha,
            "status": "OPAQUE_PENDING_RECORD_BOUNDARY_VALIDATION",
            "note": "No MLB strings are emitted until all original record boundaries validate.",
        },
    }

    source_catalog = {
        **metadata,
        "source_file": "sh.tex",
        "entries": [
            {key: row[key] for key in (
                "key", "kind", "section", "index", "source_text", "source_sha256"
            )}
            for row in rows
        ],
    }
    translations = {
        **metadata,
        "translation_status": "RU_SOURCE_VERIFIED_WITH_CURATED_PLACEHOLDER_TRANSLATIONS",
        "entries": [
            {key: row[key] for key in (
                "key", "kind", "section", "index", "source_sha256",
                "translation", "translation_reason"
            )}
            for row in rows
        ],
    }
    audit = {
        **metadata,
        "source_bytes": {"sh.tex": len(tex_data), "stronghold.mlb": mlb_bytes},
        "tex_string_slots": slot_count,
        "tex_strings_nonempty": len(rows),
        "tex_strings_with_cyrillic": cyrillic_count,
        "tex_source_encoding": source_encoding,
        "tex_latin_only_entries": len(latin_only),
        "tex_curated_entries": sum(
            str(row["translation_reason"]).startswith("curated") for row in rows
        ),
        "translation_coverage": "100%",
        "runtime_catalog": "SHLC v1; only sh.tex records are included",
    }

    if args.output_dir.exists() or args.output_dir.is_symlink():
        raise ExtractError("output directory already exists")
    args.output_dir.mkdir(parents=True)
    atomic_json(args.output_dir / "sh_tex.source.json", source_catalog)
    atomic_json(args.output_dir / "ru.translation.json", translations)
    atomic_json(args.output_dir / "ru.source.audit.json", audit)
    return audit


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data-root", type=Path, required=True)
    parser.add_argument("--source-archive", type=Path, required=True)
    parser.add_argument("--source-archive-sha256", required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--manifest-sha256", required=True)
    parser.add_argument("--source-label", required=True)
    parser.add_argument("--source-provenance", required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    try:
        audit = extract(args)
    except (OSError, UnicodeDecodeError, ValueError, struct.error, json.JSONDecodeError) as error:
        print(f"RU_TEX_EXTRACT_FAIL: {error}", file=sys.stderr)
        return 2
    summary = {
        key: audit[key] for key in (
            "tex_string_slots", "tex_strings_nonempty", "tex_strings_with_cyrillic",
            "tex_source_encoding", "tex_latin_only_entries", "tex_curated_entries", "translation_coverage",
            "source_text_manifest_sha256",
        )
    }
    print("RU_TEX_EXTRACT_PASS " + json.dumps(summary, ensure_ascii=False))
    print("MLB_STATUS=OPAQUE_PENDING_RECORD_BOUNDARY_VALIDATION")
    print("OUTPUT_CONTAINS_PROPRIETARY_STRINGS=TRUE; KEEP_LOCAL_ONLY")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
