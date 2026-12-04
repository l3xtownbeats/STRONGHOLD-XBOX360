#!/usr/bin/env python3
"""Regression tests for HD TEX source decoding and editorial-note rejection."""
from __future__ import annotations

import struct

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


def main() -> None:
    test_cp1251_widened_hd_text_is_decoded()
    test_native_utf16_russian_is_not_reclassified()
    test_translator_note_is_blocking_not_player_copy()
    test_known_brand_labels_are_not_auto_translated()
    print("PASS: HD TEX CP1251 decoding, native UTF-16 preservation and editorial-note guard")


if __name__ == "__main__":
    main()
