#!/usr/bin/env python3
"""Build a synthetic Russian SHLC v1 file for the Xenia runtime-loader probe.

This file intentionally contains no proprietary game assets or real translation
catalog. It proves only GAME: file loading, SHLC validation, key lookup and the
UTF-8 text hand-off through the native diagnostic title.
"""
from __future__ import annotations

import argparse
import hashlib
import struct
import zlib
from pathlib import Path

MAGIC = b"SHLC"
VERSION = 1
HEADER_BYTES = 32
DIRECTORY_ENTRY_BYTES = 12
MENU_KEY = 0x014F0002
MENU_TEXT = "ТЕСТОВАЯ СТРОКА"


def build_image() -> bytes:
    text = MENU_TEXT.encode("utf-8")
    payload = text + b"\x00"
    directory = struct.pack(">III", MENU_KEY, 0, len(text))
    payload_offset = HEADER_BYTES + len(directory)
    image = bytearray(payload_offset + len(payload))
    image[HEADER_BYTES:payload_offset] = directory
    image[payload_offset:] = payload
    struct.pack_into(
        ">4sHHIIIIII",
        image,
        0,
        MAGIC,
        VERSION,
        HEADER_BYTES,
        1,
        HEADER_BYTES,
        payload_offset,
        len(payload),
        0,
        0,
    )
    crc = zlib.crc32(image[HEADER_BYTES:]) & 0xFFFFFFFF
    struct.pack_into(">I", image, 24, crc)
    return bytes(image)


def validate_image(image: bytes) -> None:
    if len(image) < HEADER_BYTES:
        raise ValueError("SHLC fixture is shorter than its header")
    (
        magic, version, header_bytes, entries, directory_offset,
        payload_offset, payload_bytes, expected_crc, reserved,
    ) = struct.unpack(">4sHHIIIIII", image[:HEADER_BYTES])
    if (magic, version, header_bytes, entries, directory_offset, reserved) != (
        MAGIC, VERSION, HEADER_BYTES, 1, HEADER_BYTES, 0
    ):
        raise ValueError("SHLC fixture header is invalid")
    if payload_offset != HEADER_BYTES + DIRECTORY_ENTRY_BYTES:
        raise ValueError("SHLC fixture directory extent is invalid")
    if payload_bytes != len(image) - payload_offset:
        raise ValueError("SHLC fixture payload length is invalid")
    if zlib.crc32(image[HEADER_BYTES:]) & 0xFFFFFFFF != expected_crc:
        raise ValueError("SHLC fixture CRC-32 mismatch")
    key, relative_offset, text_bytes = struct.unpack(
        ">III", image[directory_offset:payload_offset]
    )
    expected_text = MENU_TEXT.encode("utf-8")
    if key != MENU_KEY or relative_offset != 0 or text_bytes != len(expected_text):
        raise ValueError("SHLC fixture key or string length is invalid")
    raw_text = image[payload_offset:payload_offset + text_bytes]
    if raw_text.decode("utf-8") != MENU_TEXT or image[-1] != 0:
        raise ValueError("SHLC fixture Russian menu text is invalid")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    image = build_image()
    validate_image(image)
    if len(image) != 68:
        raise ValueError(f"unexpected synthetic Russian SHLC fixture size: {len(image)}")
    if zlib.crc32(image[HEADER_BYTES:]) & 0xFFFFFFFF != struct.unpack(">I", image[24:28])[0]:
        raise ValueError("synthetic Russian SHLC fixture CRC-32 is not stable after construction")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(image)
    written = args.output.read_bytes()
    validate_image(written)
    print(
        f"SHLC_TEST_FIXTURE_CREATED key=0x{MENU_KEY:08X} entries=1 "
        f"bytes={len(written)} sha256={hashlib.sha256(written).hexdigest()} "
        f"text={MENU_TEXT}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
