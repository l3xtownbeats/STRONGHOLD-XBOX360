#!/usr/bin/env python3
"""Host tests for original sh.tex parsing, SHA binding and SHLC compilation."""
from __future__ import annotations

import hashlib
import importlib.util
import json
import struct
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


EXTRACT = load_module("extract_source_strings", ROOT / "tools/localization/extract_source_strings.py")
COMPILE = load_module("compile_locale", ROOT / "tools/localization/compile_locale.py")


def synthetic_tex() -> bytes:
    """249-section TEX with an empty string at index 0 and Cyrillic at index 1."""
    data = bytearray(1000 + 26)
    offsets = [0, 13] + [13] * 248
    struct.pack_into("<250I", data, 0, *offsets)
    cursor = 1000
    data[cursor:cursor + 4] = b"\0\0\0\0"  # empty index 0 + separator
    cursor += 4
    data[cursor:cursor + 2] = "М".encode("utf-16le")
    data[cursor + 2:cursor + 6] = b"\0\0\0\0"  # terminator + separator
    cursor += 6
    data[cursor:cursor + 8] = b"\0\0\0\0\0\0\0\0"  # trailing empty slots
    return bytes(data)


def test_tex_parser_preserves_empty_slot_indices() -> None:
    rows, slots = EXTRACT.parse_tex(synthetic_tex())
    assert slots == 4
    assert len(rows) == 1
    assert rows[0]["key"] == 0x01000001
    assert rows[0]["section"] == 0
    assert rows[0]["index"] == 1
    assert rows[0]["source_text"] == "М"


def test_extractor_and_compiler_round_trip() -> None:
    with tempfile.TemporaryDirectory(prefix="stronghold-ru-locale-test-") as temp:
        root = Path(temp)
        data_root = root / "data"
        data_root.mkdir()
        (data_root / "sh.tex").write_bytes(synthetic_tex())
        (data_root / "stronghold.mlb").write_bytes(b"\x01\x00opaque-mlb")
        archive = root / "Stronghold2001.rar"
        archive.write_bytes(b"source archive fixture")
        manifest = data_root / "SHA256SUMS.txt"
        rows = [
            f"{hashlib.sha256((data_root / name).read_bytes()).hexdigest()}  {name}"
            for name in ("sh.tex", "stronghold.mlb")
        ]
        manifest.write_text("\n".join(rows) + "\n", encoding="utf-8")
        manifest_sha = hashlib.sha256(manifest.read_bytes()).hexdigest()
        archive_sha = hashlib.sha256(archive.read_bytes()).hexdigest()
        output_dir = root / "catalog"

        args = type("Args", (), {
            "data_root": data_root,
            "source_archive": archive,
            "source_archive_sha256": archive_sha,
            "manifest": manifest,
            "manifest_sha256": manifest_sha,
            "source_label": "Stronghold 2001 retail",
            "source_provenance": "private unit-test fixture",
            "output_dir": output_dir,
        })()
        audit = EXTRACT.extract(args)
        assert audit["tex_string_slots"] == 4
        assert audit["tex_strings_nonempty"] == 1
        assert audit["tex_strings_with_cyrillic"] == 1
        assert audit["translation_coverage"] == "100%"
        assert audit["mlb"]["status"] == "OPAQUE_PENDING_RECORD_BOUNDARY_VALIDATION"

        source_path = output_dir / "sh_tex.source.json"
        translations_path = output_dir / "ru.translation.json"
        translated = json.loads(translations_path.read_text(encoding="utf-8"))
        assert translated["entries"][0]["key"] == 0x01000001
        assert translated["entries"][0]["translation"] == "М"

        runtime_path = output_dir / "stronghold-ru.loc1"
        result = COMPILE.compile_catalog(source_path, translations_path, runtime_path)
        image = runtime_path.read_bytes()
        magic, version, header_bytes, count, directory_offset, payload_offset, payload_bytes, crc, reserved = (
            struct.unpack(">4sHHIIIIII", image[:32])
        )
        assert magic == b"SHLC"
        assert version == 1 and header_bytes == 32 and reserved == 0
        assert count == 1 and directory_offset == 32
        assert payload_offset == 44
        assert payload_bytes == len(image) - payload_offset
        assert zlib.crc32(image[directory_offset:]) & 0xFFFFFFFF == crc
        assert image[payload_offset:-1].decode("utf-8") == "М"
        assert image[-1] == 0
        assert result["sha256"] == hashlib.sha256(image).hexdigest()
        assert result["bytes"] == len(image)

        # Compile fails closed on missing translation coverage.
        translated["entries"][0]["translation"] = ""
        translations_path.write_text(json.dumps(translated, ensure_ascii=False), encoding="utf-8")
        failed = output_dir / "must-not-exist.loc1"
        try:
            COMPILE.compile_catalog(source_path, translations_path, failed)
        except COMPILE.LocaleBuildError as error:
            assert "missing translation" in str(error)
        else:
            raise AssertionError("empty Russian translation should fail")
        assert not failed.exists()


def test_translation_rejects_stale_source_hash() -> None:
    with tempfile.TemporaryDirectory(prefix="stronghold-ru-stale-test-") as temp:
        root = Path(temp)
        source_text = "Привет"
        source_hash = hashlib.sha256(source_text.encode("utf-8")).hexdigest()
        source_files = {"sh.tex": "a" * 64, "stronghold.mlb": "b" * 64}
        source_manifest = hashlib.sha256(
            json.dumps(source_files, sort_keys=True, separators=(",", ":")).encode("utf-8")
        ).hexdigest()
        source = {
            "schema_version": 1,
            "source_file_sha256": source_files,
            "source_text_manifest_sha256": source_manifest,
            "entries": [{
                "key": 0x01000000, "source_text": source_text, "source_sha256": source_hash
            }],
        }
        translations = {
            "schema_version": 1,
            "language": "ru",
            "translation_status": "RU_SOURCE_VERIFIED_WITH_CURATED_PLACEHOLDER_TRANSLATIONS",
            "source_file_sha256": source_files,
            "source_text_manifest_sha256": source_manifest,
            "entries": [{
                "key": 0x01000000, "source_sha256": "0" * 64, "translation": "Привет"
            }],
        }
        source_path = root / "source.json"
        translation_path = root / "translations.json"
        source_path.write_text(json.dumps(source, ensure_ascii=False), encoding="utf-8")
        translation_path.write_text(json.dumps(translations, ensure_ascii=False), encoding="utf-8")
        try:
            COMPILE.compile_catalog(source_path, translation_path, root / "bad.loc1")
        except COMPILE.LocaleBuildError as error:
            assert "stale source binding" in str(error)
        else:
            raise AssertionError("stale source hash should fail")


if __name__ == "__main__":
    test_tex_parser_preserves_empty_slot_indices()
    test_extractor_and_compiler_round_trip()
    test_translation_rejects_stale_source_hash()
    print("PASS: original TEX slot indexing, SHA-bound extraction, SHLC compile and fail-closed coverage")
