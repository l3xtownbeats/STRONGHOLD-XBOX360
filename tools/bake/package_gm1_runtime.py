#!/usr/bin/env python3
"""Validate and package a private GM1 SHBE atlas into the exact XEX runtime path."""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import zipfile
import zlib
from pathlib import Path

HEADER = struct.Struct(">4sHHII")
PREFIX = struct.Struct(">II")
MAGIC = b"SHBE"
VERSION = 1
KIND_RGBA8 = 2
MAX_FILE_BYTES = 8 * 1024 * 1024
MAX_DIMENSION = 8192
RUNTIME_RELATIVE = Path("data") / "bake" / "tile_land8-atlas.shbe"


def validate_shbe(source: Path) -> tuple[bytes, dict[str, object]]:
    raw = source.read_bytes()
    if not raw or len(raw) > MAX_FILE_BYTES:
        raise ValueError(f"SHBE size must be 1..{MAX_FILE_BYTES} bytes")
    if len(raw) < HEADER.size + PREFIX.size:
        raise ValueError("truncated SHBE header/prefix")
    magic, version, kind, expected_pixels, expected_crc = HEADER.unpack_from(raw)
    if (magic, version, kind) != (MAGIC, VERSION, KIND_RGBA8):
        raise ValueError("expected SHBE v1 RGBA8")
    payload = raw[HEADER.size:]
    width, height = PREFIX.unpack_from(payload)
    if not width or not height or width > MAX_DIMENSION or height > MAX_DIMENSION:
        raise ValueError("SHBE dimensions are zero or exceed the runtime limit")
    pixels = width * height
    if pixels > 0xFFFFFFFF or expected_pixels != pixels:
        raise ValueError("SHBE pixel count does not match dimensions")
    expected_length = PREFIX.size + pixels * 4
    if len(payload) != expected_length:
        raise ValueError("SHBE RGBA payload length does not match dimensions")
    actual_crc = zlib.crc32(payload) & 0xFFFFFFFF
    if actual_crc != expected_crc:
        raise ValueError("SHBE payload CRC32 mismatch")
    details = {
        "format": "SHBE",
        "version": VERSION,
        "kind": "RGBA8",
        "width": width,
        "height": height,
        "pixels": pixels,
        "bytes": len(raw),
        "crc32": f"{actual_crc:08x}",
        "sha256": hashlib.sha256(raw).hexdigest(),
        "runtime_path": "game:/data/bake/tile_land8-atlas.shbe",
    }
    return raw, details


def write_package(source: Path, output_dir: Path) -> Path:
    raw, details = validate_shbe(source)
    output_dir.mkdir(parents=True, exist_ok=True)
    runtime_file = output_dir / RUNTIME_RELATIVE
    runtime_file.parent.mkdir(parents=True, exist_ok=True)
    runtime_file.write_bytes(raw)

    manifest_file = runtime_file.with_name("tile_land8-atlas.manifest.json")
    manifest_file.write_text(
        json.dumps(details, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )
    install_file = output_dir / "INSTALL_RU.txt"
    install_file.write_text(
        "STRONGHOLD 2001 / XBOX 360 — PRIVATE GM1 ATLAS\n"
        "\n"
        "Распакуйте содержимое архива в корень игры:\n"
        "Hdd1:\\Games\\Stronghold360\\\n"
        "Итоговый путь файла:\n"
        "Hdd1:\\Games\\Stronghold360\\data\\bake\\tile_land8-atlas.shbe\n"
        "\n"
        "В XEX используется game:/data/bake/tile_land8-atlas.shbe.\n"
        "В меню порта нажмите Y, чтобы открыть GM1 atlas.\n"
        "Исходный GM1 не включён. Это приватный производный ресурс; не публикуйте\n"
        "и не распространяйте его отдельно от правомерно принадлежащей игры.\n"
        "Формат SHBE v1 RGBA8; CRC32 и SHA-256 указаны в manifest.\n",
        encoding="utf-8",
    )
    checksum_file = output_dir / "SHA256SUMS.txt"
    checksum_lines = []
    for path in (runtime_file, manifest_file, install_file):
        checksum_lines.append(
            f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.relative_to(output_dir).as_posix()}"
        )
    checksum_file.write_text("\n".join(checksum_lines) + "\n", encoding="ascii")

    archive = output_dir.with_suffix(".zip")
    archive.parent.mkdir(parents=True, exist_ok=True)
    members = (runtime_file, manifest_file, install_file, checksum_file)
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for path in members:
            info = zipfile.ZipInfo(path.relative_to(output_dir).as_posix())
            info.date_time = (2026, 1, 1, 0, 0, 0)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            zf.writestr(info, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    return archive


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_shbe", type=Path)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    archive = write_package(args.input_shbe, args.output_dir)
    print(f"GM1_RUNTIME_PACKAGE_PASS archive={archive}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
