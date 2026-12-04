#!/usr/bin/env python3
"""Host tests for HD/original Stronghold TEX extraction and SHLC compilation."""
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


EXTRACT = load_module(
    "extract_source_strings", ROOT / "tools/localization/extract_source_strings.py"
)
COMPILE = load_module(
    "compile_locale", ROOT / "tools/localization/compile_locale.py"
)


def make_tex(text: str, *, cp1251_widened: bool) -> bytes:
    encoded = text.encode("cp1251" if cp1251_widened else "utf-16le")
    if cp1251_widened:
        raw = b"".join(bytes((byte, 0)) for byte in encoded)
    else:
        raw = encoded

    records = raw + b"\0\0" + b"\0\0" + b"\0\0\0\0\0\0"
    data = bytearray(1000 + len(records))
    offsets = [0, len(records) // 2] + [len(records) // 2] * 248
    struct.pack_into("<250I", data, 0, *offsets)
    data[1000:] = records
    return bytes(data)


def make_scan_report(archive: Path) -> Path:
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    report = {
        "schema_version": 1,
        "scanner": "ClamAV",
        "scanner_version": "synthetic-test",
        "scan_result": "CLEAN",
        "scan_exit_code": 0,
        "source_archive_sha256": digest,
        "source_archive_size_bytes": archive.stat().st_size,
    }
    path = archive.with_suffix(".scan.json")
    path.write_text(json.dumps(report), encoding="utf-8")
    return path


def test_tex_supports_utf16_and_cp1251_widened() -> None:
    utf16_rows = EXTRACT.parse_tex(make_tex("Меню", cp1251_widened=False))
    cp1251_rows = EXTRACT.parse_tex(make_tex("Меню", cp1251_widened=True))

    assert len(utf16_rows) == 1
    assert len(cp1251_rows) == 1
    assert utf16_rows[0]["source_text"] == "Меню"
    assert utf16_rows[0]["encoding"] == "utf-16le"
    assert cp1251_rows[0]["source_text"] == "Меню"
    assert cp1251_rows[0]["encoding"] == "cp1251-widened"
    assert utf16_rows[0]["key"] == 0x01000000
    assert cp1251_rows[0]["key"] == 0x01000000


def test_extractor_and_compiler_round_trip_on_hd_fixture() -> None:
    with tempfile.TemporaryDirectory(prefix="stronghold-ru-hd-locale-test-") as temp:
        root = Path(temp)
        data_root = root / "data"
        data_root.mkdir()
        (data_root / "sh.tex").write_bytes(
            make_tex("Главное меню", cp1251_widened=True)
        )
        (data_root / "stronghold.mlb").write_bytes(b"\x00\x00")
        archive = root / "StrongholdHD.rar"
        archive.write_bytes(b"source archive fixture")
        scan_report = make_scan_report(archive)
        output_dir = root / "catalog"

        audit = EXTRACT.extract(
            data_root,
            archive,
            scan_report,
            output_dir,
            "Stronghold HD",
            "private synthetic fixture for unit tests",
        )
        assert audit["tex_strings"] == 1
        assert audit["mlb_strings"] == 0
        assert audit["total_strings"] == 1
        assert "source_text_manifest_sha256" in audit

        source_path = output_dir / "sh_tex.source.json"
        translation_path = output_dir / "ru.translation-template.json"
        translated = json.loads(translation_path.read_text(encoding="utf-8"))
        assert translated["source_file_sha256"]["sh.tex"] == hashlib.sha256(
            (data_root / "sh.tex").read_bytes()
        ).hexdigest()
        assert translated["entries"][0]["encoding"] if "encoding" in translated["entries"][0] else True

        source_catalog = json.loads(source_path.read_text(encoding="utf-8"))
        assert source_catalog["entries"][0]["encoding"] == "cp1251-widened"
        assert source_catalog["entries"][0]["source_text"] == "Главное меню"

        translated["translation_status"] = (
            "RU_SOURCE_VERIFIED_WITH_CURATED_PLACEHOLDER_TRANSLATIONS"
        )
        translated["entries"][0]["translation"] = "Главное меню"
        translation_path.write_text(
            json.dumps(translated, ensure_ascii=False),
            encoding="utf-8",
        )

        runtime_path = output_dir / "stronghold-ru.loc1"
        result = COMPILE.compile_catalog(
            source_path,
            translation_path,
            runtime_path,
        )
        image = runtime_path.read_bytes()
        (
            magic,
            version,
            header_bytes,
            count,
            directory_offset,
            payload_offset,
            payload_bytes,
            crc,
            reserved,
        ) = struct.unpack(">4sHHIIIIII", image[:32])
        assert magic == b"SHLC"
        assert version == 1 and header_bytes == 32 and reserved == 0
        assert count == 1 and directory_offset == 32
        assert payload_offset == 44
        assert payload_bytes == len("Главное меню".encode("utf-8")) + 1
        assert zlib.crc32(image[directory_offset:]) & 0xFFFFFFFF == crc
        assert image[payload_offset:-1].decode("utf-8") == "Главное меню"
        assert image[-1] == 0
        assert result["sha256"] == hashlib.sha256(image).hexdigest()


def test_translation_rejects_stale_source_hash() -> None:
    with tempfile.TemporaryDirectory(prefix="stronghold-ru-stale-test-") as temp:
        root = Path(temp)
        source_text = "Привет"
        source_hash = hashlib.sha256(source_text.encode("utf-8")).hexdigest()
        source_files = {"sh.tex": "a" * 64, "stronghold.mlb": "b" * 64}
        source_manifest = hashlib.sha256(
            json.dumps(source_files, sort_keys=True, separators=(",", ":")).encode(
                "utf-8"
            )
        ).hexdigest()
        source = {
            "schema_version": 1,
            "source_file_sha256": source_files,
            "source_text_manifest_sha256": source_manifest,
            "entries": [
                {
                    "key": 0x01000000,
                    "source_text": source_text,
                    "source_sha256": source_hash,
                }
            ],
        }
        translations = {
            "schema_version": 1,
            "language": "ru",
            "translation_status": "RU_SOURCE_VERIFIED_WITH_CURATED_PLACEHOLDER_TRANSLATIONS",
            "source_file_sha256": source_files,
            "source_text_manifest_sha256": source_manifest,
            "entries": [
                {
                    "key": 0x01000000,
                    "source_sha256": "0" * 64,
                    "translation": "Привет",
                }
            ],
        }
        source_path = root / "source.json"
        translation_path = root / "translations.json"
        source_path.write_text(
            json.dumps(source, ensure_ascii=False), encoding="utf-8"
        )
        translation_path.write_text(
            json.dumps(translations, ensure_ascii=False), encoding="utf-8"
        )
        try:
            COMPILE.compile_catalog(
                source_path,
                translation_path,
                root / "bad.loc1",
            )
        except COMPILE.LocaleBuildError as error:
            assert "stale source binding" in str(error)
        else:
            raise AssertionError("stale source binding should fail")


if __name__ == "__main__":
    test_tex_supports_utf16_and_cp1251_widened()
    test_extractor_and_compiler_round_trip_on_hd_fixture()
    test_translation_rejects_stale_source_hash()
    print(
        "PASS: HD CP1251-widened/UTF-16 TEX extraction, "
        "SHA-bound SHLC compile and fail-closed coverage"
    )
