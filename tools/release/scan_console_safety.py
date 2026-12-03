#!/usr/bin/env python3
"""R101: reject NAND/flash calls and device paths in runtime sources and XEX images."""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

SOURCE_SUFFIXES = {".c", ".h", ".cc", ".cpp", ".hpp", ".inc", ".S", ".s", ".asm"}
FORBIDDEN_CALL = re.compile(
    rb"\b(?:XeKeys[A-Za-z0-9_]*|Flash[A-Za-z0-9_]*|"
    rb"Ex(?:Get|Set)XConfigSetting|Ex(?:Query|Save)NonVolatileSetting|"
    rb"ExReadWriteRefurbInfo|XamGet(?:ConsoleID|SystemConfigSetting)|"
    rb"Hal(?:Read|Write)(?:SMBus|Flash|Nand)[A-Za-z0-9_]*)\s*\(",
    re.IGNORECASE,
)
FORBIDDEN_PATH = re.compile(
    rb"(?:\b(?:flash|nand|rawflash|keyvault|kv)\s*:\s*[/\\]?"
    rb"|\\device\\(?:flash|nand|keyvault)(?:\\|\b)"
    rb"|(?:^|[/\\])(?:flash|nand|keyvault)(?:[/\\]|$))",
    re.IGNORECASE,
)
FORBIDDEN_SYMBOL = re.compile(
    rb"\b(?:XeKeys[A-Za-z0-9_]*|Ex(?:Get|Set)XConfigSetting|"
    rb"Ex(?:Query|Save)NonVolatileSetting|ExReadWriteRefurbInfo|"
    rb"XamGet(?:ConsoleID|SystemConfigSetting))\b",
    re.IGNORECASE,
)
FORBIDDEN_IMPORT = re.compile(
    r"^(?:XeKeys[A-Za-z0-9_]*|Flash[A-Za-z0-9_]*|"
    r"ExGetXConfigSetting|ExSetXConfigSetting|"
    r"ExQueryNonVolatileSetting|ExSaveNonVolatileSetting|"
    r"ExReadWriteRefurbInfo|XamGetConsoleID|XamGetSystemConfigSetting)$",
    re.IGNORECASE,
)


def scan_bytes(label: str, data: bytes) -> list[str]:
    errors: list[str] = []
    patterns = (
        (FORBIDDEN_CALL, "NAND/flash function reference"),
        (FORBIDDEN_PATH, "NAND/flash device path"),
        (FORBIDDEN_SYMBOL, "NAND/flash API symbol"),
    )
    for pattern, description in patterns:
        match = pattern.search(data)
        if match:
            errors.append(f"{label}: {description}: {match.group(0)!r}")
    # UTF-16LE/BE byte strings at either alignment.
    for alignment in (0, 1):
        wide = data[alignment::2]
        for pattern, description in patterns:
            match = pattern.search(wide)
            if match:
                errors.append(
                    f"{label}: UTF-16 alignment {alignment} {description}: {match.group(0)!r}"
                )
    return errors


def scan_imports(label: str, libraries: list[dict[str, object]]) -> tuple[list[str], int]:
    errors: list[str] = []
    checked = 0
    for library in libraries:
        library_name = str(library.get("library", "<unknown>"))
        functions = library.get("functions", [])
        if not isinstance(functions, list):
            errors.append(f"{label}: malformed import list in {library_name}")
            continue
        for function in functions:
            checked += 1
            if not isinstance(function, dict):
                errors.append(f"{label}: malformed import record in {library_name}")
                continue
            name = str(function.get("name", ""))
            if not name or name.startswith("ordinal_"):
                errors.append(f"{label}: unresolved XEX import {library_name}!{name or '<empty>'}")
                continue
            if FORBIDDEN_IMPORT.fullmatch(name):
                errors.append(f"{label}: forbidden XEX import {library_name}!{name}")
    return errors, checked



def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--readme", type=Path, required=True)
    parser.add_argument("--xex", type=Path, action="append", default=[])
    parser.add_argument("--sdk-imports", type=Path)
    parser.add_argument("--title-id-cmake", type=Path)
    args = parser.parse_args()

    errors: list[str] = []
    import_count = 0
    source_files = sorted(
        p for p in args.source_root.rglob("*")
        if p.is_file() and p.suffix in SOURCE_SUFFIXES
    )
    for path in source_files:
        errors.extend(scan_bytes(str(path), path.read_bytes()))
    if args.xex and args.sdk_imports is None:
        errors.append("--sdk-imports is required when scanning XEX imports")
    for path in args.xex:
        if not path.is_file():
            errors.append(f"{path}: XEX input missing")
            continue
        errors.extend(scan_bytes(str(path), path.read_bytes()))
        if args.sdk_imports is not None:
            try:
                from inspect_xex2 import inspect as inspect_xex2
                report = inspect_xex2(
                    path, args.sdk_imports, args.title_id_cmake, include_image=True
                )
                expanded_image = report.pop("_expanded_image")
                if not isinstance(expanded_image, bytes):
                    raise ValueError("XEX inspector did not return expanded image bytes")
                errors.extend(scan_bytes(f"{path} [expanded image]", expanded_image))
                import_errors, checked = scan_imports(str(path), report["import_libraries"])
                import_count += checked
                errors.extend(import_errors)
            except (OSError, ValueError, KeyError, TypeError) as exc:
                errors.append(f"{path}: XEX import/image inspection failed: {exc}")

    readme = args.readme.read_text(encoding="utf-8")
    required_en = "The port does not access NAND: neither reading nor writing."
    required_ru = "порт не обращается к NAND: ни чтение, ни запись"
    if required_en not in readme:
        errors.append(f"{args.readme}: mandatory English NAND statement missing")
    if required_ru not in readme:
        errors.append(f"{args.readme}: mandatory Russian NAND statement missing")

    if errors:
        print("\n".join(f"R101_FAIL {error}" for error in errors), file=sys.stderr)
        return 1
    print(
        f"R101_PASS source_files={len(source_files)} "
        f"xex_files={len(args.xex)} imports={import_count} nand=0 flash=0"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
