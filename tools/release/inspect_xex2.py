#!/usr/bin/env python3
"""Inspect XEX2 sections and actual imported ordinals; reject devkit/debug imports."""

from __future__ import annotations

import argparse
import json
import re
import struct
import sys
from pathlib import Path

KEY_FILE_FORMAT_INFO = 0x000003FF
KEY_IMPORT_LIBRARIES = 0x000103FF
KEY_EXECUTION_INFO = 0x00040006
ALLOWED_LIBRARIES = {"xboxkrnl.exe", "xam.xex"}
FORBIDDEN_IMPORT = re.compile(r"(?:^dbg|debug|^kd|xbdm)", re.IGNORECASE)


def be32(data: bytes, offset: int) -> int:
    return struct.unpack_from(">I", data, offset)[0]


def title_id_from_cmake(path: Path) -> int:
    text = path.read_text(encoding="utf-8")
    match = re.search(
        r"set\s*\(\s*STRONGHOLD_TITLE_ID\s+(0x[0-9a-fA-F]+|[0-9]+)",
        text,
    )
    if not match:
        raise ValueError(f"cannot find STRONGHOLD_TITLE_ID in {path}")
    return int(match.group(1), 0)


def parse_sdk_import_names(path: Path) -> dict[str, dict[int, str]]:
    result: dict[str, dict[int, str]] = {}
    for line_number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        fields = line.split()
        if len(fields) < 3:
            raise ValueError(f"{path}:{line_number}: malformed import catalogue line")
        library, ordinal_text, name = fields[:3]
        try:
            ordinal = int(ordinal_text, 0)
        except ValueError as exc:
            raise ValueError(f"{path}:{line_number}: invalid ordinal {ordinal_text}") from exc
        result.setdefault(library, {})[ordinal] = name
    return result


def parse_optional_headers(data: bytes, header_size: int, header_count: int) -> dict[int, int]:
    table_start = 0x18
    table_end = table_start + header_count * 8
    if header_count == 0 or table_end > header_size or table_end > len(data):
        raise ValueError("invalid XEX2 optional-header table bounds")
    result: dict[int, int] = {}
    for index in range(header_count):
        key, value = struct.unpack_from(">II", data, table_start + index * 8)
        if key in result:
            raise ValueError(f"duplicate XEX2 optional header {key:#010x}")
        result[key] = value
    return result


def parse_xex_imports(
    data: bytes,
    header_size: int,
    import_offset: int,
    image: bytes,
    image_base: int,
    symbols: dict[str, dict[int, str]],
) -> list[dict[str, object]]:
    if import_offset < 0 or import_offset + 12 > header_size:
        raise ValueError("XEX2 import-libraries header is outside the XEX header")
    block_size, strings_size, library_count = struct.unpack_from(">III", data, import_offset)
    block_end = import_offset + block_size
    strings_start = import_offset + 12
    strings_end = strings_start + strings_size
    if block_size < 12 or block_end != header_size or strings_end > block_end:
        raise ValueError("invalid XEX2 import-libraries block size")
    strings = data[strings_start:strings_end]
    # The pinned elf2xex.py stores aligned library names and records their
    # ordinal index, not a byte offset into this string array.
    library_names: list[str] = []
    string_cursor = 0
    for _ in range(library_count):
        name_end = strings.find(bytes([0]), string_cursor)
        if name_end < 0:
            raise ValueError("unterminated XEX2 import-library name table")
        try:
            library_names.append(strings[string_cursor:name_end].decode("ascii"))
        except UnicodeDecodeError as exc:
            raise ValueError("non-ASCII XEX2 import-library name") from exc
        string_cursor = (name_end + 1 + 3) & ~3
    if string_cursor != len(strings):
        raise ValueError("unexpected bytes in XEX2 import-library name table")

    cursor = strings_end
    libraries: list[dict[str, object]] = []

    for _ in range(library_count):
        if cursor + 40 > block_end:
            raise ValueError("truncated XEX2 import-library record")
        record_size = be32(data, cursor)
        if record_size < 40 or cursor + record_size > block_end:
            raise ValueError("invalid XEX2 import-library record size")
        library_id, version, minimum_version, name_index, function_count = struct.unpack_from(
            ">IIIHH", data, cursor + 24
        )
        function_table = cursor + 40
        function_end = function_table + function_count * 4
        if function_end > cursor + record_size:
            raise ValueError("XEX2 import-function table exceeds its record")
        if name_index >= len(library_names):
            raise ValueError("XEX2 import-library name index is out of range")
        library_name = library_names[name_index]

        ordinals: set[int] = set()
        for index in range(function_count):
            address = be32(data, function_table + index * 4)
            image_offset = address - image_base
            if image_offset < 0 or image_offset + 4 > len(image):
                raise ValueError(
                    f"{library_name}: import thunk VA {address:#010x} is outside the image"
                )
            thunk_word = be32(image, image_offset)
            ordinals.add(thunk_word & 0xFFFF)

        imported_functions = [
            {
                "ordinal": ordinal,
                "name": symbols.get(library_name, {}).get(ordinal, f"ordinal_{ordinal:#06x}"),
            }
            for ordinal in sorted(ordinals)
        ]
        libraries.append(
            {
                "library": library_name,
                "library_id": f"0x{library_id:08X}",
                "version": version,
                "minimum_version": minimum_version,
                "function_table_entries": function_count,
                "functions": imported_functions,
            }
        )
        cursor += record_size

    if cursor != block_end:
        raise ValueError("unexpected trailing bytes in XEX2 import-libraries block")
    return libraries


def expand_xex_image(
    data: bytes, header_size: int, format_info_offset: int, image_size: int
) -> tuple[bytes, dict[str, object]]:
    if format_info_offset < 0 or format_info_offset + 8 > header_size:
        raise ValueError("XEX2 file-format info header is out of range")
    format_size, encryption, compression = struct.unpack_from(">IHH", data, format_info_offset)
    if format_size < 8 or format_size % 8 != 0:
        raise ValueError("invalid XEX2 file-format info size")
    pair_count = (format_size - 8) // 8
    if format_info_offset + format_size > header_size or pair_count == 0:
        raise ValueError("XEX2 compression-block table is out of range")
    if encryption != 0:
        raise ValueError(f"unsupported XEX2 encryption mode {encryption}")
    if compression != 1:
        raise ValueError(f"unsupported XEX2 compression mode {compression}")

    image = bytearray()
    file_cursor = header_size
    blocks: list[dict[str, int]] = []
    for index in range(pair_count):
        data_bytes, zero_bytes = struct.unpack_from(">II", data, format_info_offset + 8 + index * 8)
        if data_bytes == 0 and zero_bytes == 0:
            raise ValueError(f"empty XEX2 compression block {index}")
        if file_cursor + data_bytes > len(data):
            raise ValueError("XEX2 compressed image data is truncated")
        image.extend(data[file_cursor:file_cursor + data_bytes])
        image.extend(bytes(zero_bytes))
        file_cursor += data_bytes
        if len(image) > image_size:
            raise ValueError("expanded XEX2 image exceeds security image_size")
        blocks.append({"data_bytes": data_bytes, "zero_bytes": zero_bytes})

    if len(image) < image_size:
        image.extend(bytes(image_size - len(image)))
    if len(image) != image_size:
        raise ValueError("expanded XEX2 image size mismatch")
    return bytes(image), {
        "encryption": encryption,
        "compression": compression,
        "compression_blocks": blocks,
        "stored_image_bytes": file_cursor - header_size,
        "expanded_image_bytes": len(image),
    }


def parse_pe_sections(image: bytes) -> list[dict[str, object]]:
    if len(image) < 0x40:
        raise ValueError("XEX2 image is too small for a DOS header")
    pe_offset = struct.unpack_from("<I", image, 0x3C)[0]
    if pe_offset + 24 > len(image) or image[pe_offset:pe_offset + 4] != b"PE\0\0":
        raise ValueError("invalid PE signature in expanded XEX2 image")
    machine, section_count, _, _, _, optional_size, _ = struct.unpack_from(
        "<HHIIIHH", image, pe_offset + 4
    )
    section_table = pe_offset + 4 + 20 + optional_size
    if section_count == 0 or section_table + section_count * 40 > len(image):
        raise ValueError("invalid PE section table bounds")
    sections: list[dict[str, object]] = []
    for index in range(section_count):
        values = struct.unpack_from("<8sIIIIIIHHI", image, section_table + index * 40)
        name = values[0].rstrip(b"\0").decode("ascii", errors="replace")
        sections.append(
            {
                "name": name,
                "virtual_size": values[1],
                "virtual_address": f"0x{values[2]:08X}",
                "raw_size": values[3],
                "characteristics": f"0x{values[9]:08X}",
            }
        )
    return [{"machine": f"0x{machine:04X}"}, *sections]


def inspect(xex_path: Path, imports_path: Path, title_id_cmake: Path | None, include_image: bool = False) -> dict[str, object]:
    data = xex_path.read_bytes()
    if len(data) < 0x18 or data[:4] != b"XEX2":
        raise ValueError("invalid or truncated XEX2 file")
    _, module_flags, header_size, _, security_offset, header_count = struct.unpack_from(
        ">4sIIIII", data, 0
    )
    if header_size < 0x18 or header_size > len(data):
        raise ValueError("invalid XEX2 header_size")
    if security_offset < 0x18 or security_offset + 0x184 > header_size:
        raise ValueError("XEX2 security info is outside the header")
    optional = parse_optional_headers(data, header_size, header_count)
    for required in (KEY_FILE_FORMAT_INFO, KEY_IMPORT_LIBRARIES, KEY_EXECUTION_INFO):
        if required not in optional:
            raise ValueError(f"missing required XEX2 optional header {required:#010x}")

    security_size, image_size = struct.unpack_from(">II", data, security_offset)
    if security_size < 0x184 or image_size == 0:
        raise ValueError("invalid XEX2 security info")
    image_base = be32(data, security_offset + 0x110)
    image, compression_report = expand_xex_image(
        data, header_size, optional[KEY_FILE_FORMAT_INFO], image_size
    )

    execution_offset = optional[KEY_EXECUTION_INFO]
    if execution_offset < 0 or execution_offset + 20 > header_size:
        raise ValueError("XEX2 execution info is out of range")
    title_id = be32(data, execution_offset + 12)
    expected_title_id = title_id_from_cmake(title_id_cmake) if title_id_cmake else None
    if expected_title_id is not None and title_id != expected_title_id:
        raise ValueError(
            f"XEX TitleID {title_id:08X} differs from SSOT {expected_title_id:08X}"
        )

    symbols = parse_sdk_import_names(imports_path)
    libraries = parse_xex_imports(
        data,
        header_size,
        optional[KEY_IMPORT_LIBRARIES],
        image,
        image_base,
        symbols,
    )
    if not libraries:
        raise ValueError("XEX2 contains no import libraries")

    library_names = {str(item["library"]) for item in libraries}
    unexpected_libraries = sorted(library_names - ALLOWED_LIBRARIES)
    if unexpected_libraries:
        raise ValueError(f"non-retail/devkit import libraries: {unexpected_libraries}")

    forbidden: list[str] = []
    for library in libraries:
        for function in library["functions"]:
            name = str(function["name"])
            if FORBIDDEN_IMPORT.search(name):
                forbidden.append(f'{library["library"]}!{name}')
    if forbidden:
        raise ValueError(f"debug/devkit imports are forbidden in retail XEX2: {forbidden}")

    pe_sections = parse_pe_sections(image)
    report: dict[str, object] = {
        "file": xex_path.name,
        "file_bytes": len(data),
        "header_size": header_size,
        "module_flags": f"0x{module_flags:08X}",
        "security_image_size": image_size,
        "image_base": f"0x{image_base:08X}",
        "title_id": f"0x{title_id:08X}",
        "title_id_source": str(title_id_cmake) if title_id_cmake else "XEX execution info",
        "compression": compression_report,
        "pe_sections": pe_sections,
        "import_libraries": libraries,
        "retail_import_check": "PASS",
        "note": "Unsigned XEX2 is expected for FreeBoot/RGH/JTAG; no signature or console boot is claimed.",
    }
    if include_image:
        report["_expanded_image"] = image
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("xex", type=Path)
    parser.add_argument("sdk_imports", type=Path)
    parser.add_argument("--title-id-cmake", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        report = inspect(args.xex, args.sdk_imports, args.title_id_cmake)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    except (OSError, ValueError, struct.error) as exc:
        print(f"XEX2_RETAIL_CHECK_FAIL: {exc}", file=sys.stderr)
        return 1

    print(
        f'XEX2_RETAIL_CHECK_PASS file={report["file"]} '
        f'title_id={report["title_id"]} '
        f'libraries={len(report["import_libraries"])} '
        f'sections={len(report["pe_sections"]) - 1} '
        f'bytes={report["file_bytes"]}'
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
