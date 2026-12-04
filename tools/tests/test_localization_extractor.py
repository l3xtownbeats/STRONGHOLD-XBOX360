#!/usr/bin/env python3
"""Regression tests for HD TEX source decoding and editorial-note rejection."""
from __future__ import annotations

import hashlib
import struct
import tempfile
from argparse import Namespace
from pathlib import Path
import sys

# When invoked as a script, Python places tools/tests rather than the repository
# root on sys.path. Make the package import deterministic for CI and local runs.
REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
if str(REPOSITORY_ROOT) not in sys.path:
    sys.path.insert(0, str(REPOSITORY_ROOT))

from tools.localization import extract_source_strings as extractor


def make_tex(strings: list[str], encoding: str) -> bytes:
    records = bytearray()
    for value in strings:
        if encoding == "CP1251_WIDENED":
            raw = value.encode("cp1251")
            for byte in raw:
                records.extend((byte, 0))
        elif encoding == "UTF16LE":
            records.extend(value.encode("utf-16le"))
        else:
            raise AssertionError(encoding)
        records.extend(b"\x00\x00\x00\x00")

    # The legacy parser excludes the final nine-byte section trailer.
    payload = bytes(records) + (b"\x00" * 8)
    offsets = [0] + ([len(payload) // 2] * 249)
    return struct.pack("<250I", *offsets) + payload


def test_cp1251_widened_hd_text_is_decoded() -> None:
    strings = [
        "Главное меню", "Январь", "Февраль", "Март",
        "Апрель", "Июнь", "Июль", "Август",
    ]
    rows, slots, encoding = extractor.parse_tex(make_tex(strings, "CP1251_WIDENED"))
    assert slots == len(strings)
    assert encoding == "CP1251_WIDENED"
    assert [row["source_text"] for row in rows] == strings
    assert all(row["source_sha256"] for row in rows)


def test_native_utf16_russian_is_not_reclassified() -> None:
    strings = [
        "Москва", "Крепость", "Кампания", "Строительство",
        "Экономика", "Армия", "Победа", "Поражение",
    ]
    rows, slots, encoding = extractor.parse_tex(make_tex(strings, "UTF16LE"))
    assert slots == len(strings)
    assert encoding == "UTF16LE"
    assert [row["source_text"] for row in rows] == strings


def test_translator_note_is_blocking_not_player_copy() -> None:
    note = (
        "(Extra drunk messages) - translator note could just replace all "
        "the drunk 32 terms below with just 'drunk'"
    )
    translation, reason = extractor.curated_ru(note)
    assert translation == note
    assert reason == "unresolved_translator_note"


def test_known_brand_labels_are_not_auto_translated() -> None:
    for value in ("Game Spy Arcade", "Gamespy", "Copyright FireFly Studios, 2001"):
        translation, reason = extractor.curated_ru(value)
        assert translation == value
        assert reason == "preserved_brand_or_placeholder"


def test_full_extraction_fails_closed_on_translator_note() -> None:
    strings = [
        "Главное меню", "Январь", "Февраль", "Март",
        "Апрель", "Июнь", "Июль", "Сентябрь",
        "(Extra drunk messages) - translator note could just replace all the drunk 32 terms below with just 'drunk'",
    ]
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        tex = make_tex(strings, "CP1251_WIDENED")
        tex_path = root / "sh.tex"
        tex_path.write_bytes(tex)
        archive = root / "source.rar"
        archive.write_bytes(b"unit-test-source-archive")
        tex_sha = hashlib.sha256(tex).hexdigest()
        manifest_bytes = f"{tex_sha}  sh.tex\\n".encode("utf-8")
        manifest = root / "SHA256SUMS.txt"
        manifest.write_bytes(manifest_bytes)
        archive_sha = hashlib.sha256(archive.read_bytes()).hexdigest()
        args = Namespace(
            data_root=root,
            source_label="synthetic test",
            source_provenance="synthetic unit fixture",
            source_archive=archive,
            source_archive_sha256=archive_sha,
            manifest=manifest,
            manifest_sha256=hashlib.sha256(manifest_bytes).hexdigest(),
            output_dir=root / "out",
        )
        try:
            extractor.extract(args)
        except extractor.ExtractError as error:
            message = str(error)
            assert "unresolved_translator_note" in message
            assert "section=0 index=8" in message
        else:
            raise AssertionError("translator note must block locale catalog generation")


def main() -> None:
    test_cp1251_widened_hd_text_is_decoded()
    test_native_utf16_russian_is_not_reclassified()
    test_translator_note_is_blocking_not_player_copy()
    test_known_brand_labels_are_not_auto_translated()
    test_full_extraction_fails_closed_on_translator_note()
    print("PASS: HD TEX CP1251 decoding, native UTF-16 preservation and editorial-note guard")


if __name__ == "__main__":
    main()
