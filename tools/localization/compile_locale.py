#!/usr/bin/env python3
"""Compile SHA-bound Russian TEX translations to the native SHLC v1 runtime catalog."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import struct
import sys
import tempfile
import zlib
from pathlib import Path
from typing import Any

HEADER = struct.Struct(">4sHHIIIIII")
ENTRY = struct.Struct(">III")
MAGIC = b"SHLC"
VERSION = 1
HEADER_BYTES = 32
MAX_FILE_BYTES = 8 * 1024 * 1024


class LocaleBuildError(ValueError):
    """Invalid, stale or incomplete localization source."""


def read_json(path: Path) -> dict[str, Any]:
    if path.is_symlink() or not path.is_file():
        raise LocaleBuildError(f"JSON input is missing or symlinked: {path}")
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise LocaleBuildError(f"invalid JSON input {path}: {error}") from error
    if not isinstance(value, dict):
        raise LocaleBuildError(f"top-level JSON object required: {path}")
    return value


def encode_translation(value: object, key: int) -> bytes:
    if not isinstance(value, str) or value == "":
        raise LocaleBuildError(f"missing translation for key 0x{key:08X}")
    if "\0" in value or "\uFFFD" in value:
        raise LocaleBuildError(f"NUL or replacement character in translation key 0x{key:08X}")
    for character in value:
        codepoint = ord(character)
        if codepoint < 0x20 and character not in "\n\r\t":
            raise LocaleBuildError(f"control character in translation key 0x{key:08X}")
        if 0xD800 <= codepoint <= 0xDFFF:
            raise LocaleBuildError(f"unpaired surrogate in translation key 0x{key:08X}")
    try:
        return value.encode("utf-8", errors="strict")
    except UnicodeEncodeError as error:
        raise LocaleBuildError(f"invalid UTF-8 at translation key 0x{key:08X}: {error}") from error


def atomic_write(path: Path, data: bytes) -> None:
    if path.exists() or path.is_symlink():
        raise LocaleBuildError(f"refusing to overwrite locale output: {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary = tempfile.mkstemp(prefix=f".{path.name}.", dir=path.parent)
    try:
        with os.fdopen(descriptor, "wb") as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
    except BaseException:
        try:
            os.unlink(temporary)
        except OSError:
            pass
        raise


def compile_catalog(source_path: Path, translation_path: Path, output_path: Path) -> dict[str, Any]:
    source = read_json(source_path)
    translations = read_json(translation_path)
    if source.get("schema_version") != 1 or translations.get("schema_version") != 1:
        raise LocaleBuildError("unsupported source/translation schema version")
    if translations.get("language") != "ru":
        raise LocaleBuildError("translation catalog language must be 'ru'")
    if translations.get("translation_status") != "RU_SOURCE_VERIFIED_WITH_CURATED_PLACEHOLDER_TRANSLATIONS":
        raise LocaleBuildError("translation catalog is not a verified Russian source catalog")

    source_file_hashes = source.get("source_file_sha256")
    if not isinstance(source_file_hashes, dict) or source_file_hashes != translations.get("source_file_sha256"):
        raise LocaleBuildError("source file SHA-256 maps differ")
    source_manifest_sha = hashlib.sha256(
        json.dumps(source_file_hashes, sort_keys=True, separators=(",", ":")).encode("utf-8")
    ).hexdigest()
    if source.get("source_text_manifest_sha256") != source_manifest_sha:
        raise LocaleBuildError("source catalog text-manifest digest is stale")
    if translations.get("source_text_manifest_sha256") != source_manifest_sha:
        raise LocaleBuildError("translation catalog text-manifest digest is stale")

    source_entries = source.get("entries")
    translated_entries = translations.get("entries")
    if not isinstance(source_entries, list) or not isinstance(translated_entries, list):
        raise LocaleBuildError("source and translation entries must be arrays")

    expected: dict[int, str] = {}
    for item in source_entries:
        if not isinstance(item, dict):
            raise LocaleBuildError("invalid source entry")
        key = item.get("key")
        source_text = item.get("source_text")
        source_hash = item.get("source_sha256")
        if not isinstance(key, int) or isinstance(key, bool) or not 0 <= key <= 0xFFFFFFFF:
            raise LocaleBuildError("source key outside uint32")
        if not isinstance(source_text, str) or source_text == "":
            raise LocaleBuildError(f"empty source string at key 0x{key:08X}")
        actual_hash = hashlib.sha256(source_text.encode("utf-8")).hexdigest()
        if source_hash != actual_hash:
            raise LocaleBuildError(f"source string SHA mismatch at key 0x{key:08X}")
        if key in expected:
            raise LocaleBuildError(f"duplicate source key 0x{key:08X}")
        expected[key] = actual_hash
    if not expected:
        raise LocaleBuildError("source catalog contains no strings")

    by_key: dict[int, dict[str, Any]] = {}
    for item in translated_entries:
        if not isinstance(item, dict):
            raise LocaleBuildError("invalid translation entry")
        key = item.get("key")
        if not isinstance(key, int) or isinstance(key, bool) or key not in expected:
            raise LocaleBuildError(f"unknown translation key: {key!r}")
        if key in by_key:
            raise LocaleBuildError(f"duplicate translation key 0x{key:08X}")
        if item.get("source_sha256") != expected[key]:
            raise LocaleBuildError(f"stale source binding at key 0x{key:08X}")
        by_key[key] = item

    missing = sorted(set(expected) - set(by_key))
    if missing:
        sample = ", ".join(f"0x{key:08X}" for key in missing[:12])
        raise LocaleBuildError(
            f"translation coverage incomplete: {len(missing)}/{len(expected)}; {sample}"
        )

    directory = bytearray()
    payload = bytearray()
    for key in sorted(expected):
        translated = encode_translation(by_key[key].get("translation"), key)
        if len(payload) > 0xFFFFFFFF - len(translated) - 1:
            raise LocaleBuildError("locale payload offset overflows uint32")
        directory.extend(ENTRY.pack(key, len(payload), len(translated)))
        payload.extend(translated)
        payload.append(0)

    payload_offset = HEADER_BYTES + len(directory)
    total_bytes = payload_offset + len(payload)
    if total_bytes > MAX_FILE_BYTES:
        raise LocaleBuildError(f"SHLC catalog exceeds 8 MiB: {total_bytes}")
    crc = zlib.crc32(directory + payload) & 0xFFFFFFFF
    header = HEADER.pack(
        MAGIC, VERSION, HEADER_BYTES, len(expected),
        HEADER_BYTES, payload_offset, len(payload), crc, 0,
    )
    image = header + directory + payload
    if len(image) != total_bytes:
        raise LocaleBuildError("internal SHLC size mismatch")

    atomic_write(output_path, image)
    return {
        "format": "SHLC",
        "version": VERSION,
        "entries": len(expected),
        "bytes": len(image),
        "crc32": f"{crc:08x}",
        "sha256": hashlib.sha256(image).hexdigest(),
        "source_text_manifest_sha256": source_manifest_sha,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-catalog", type=Path, required=True)
    parser.add_argument("--translations", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        result = compile_catalog(args.source_catalog, args.translations, args.output)
    except (OSError, UnicodeDecodeError, ValueError, struct.error, json.JSONDecodeError) as error:
        print(f"RU_LOCALE_BUILD_FAIL: {error}", file=sys.stderr)
        return 2
    print("RU_LOCALE_BUILD_PASS " + json.dumps(result, sort_keys=True))
    print("OUTPUT_CONTAINS_PROPRIETARY_TEXT=TRUE; KEEP_LOCAL_ONLY")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
