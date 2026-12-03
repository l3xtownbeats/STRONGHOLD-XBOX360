#!/usr/bin/env python3
"""R101: reject NAND/flash calls and device paths in runtime sources and XEX images."""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

SOURCE_SUFFIXES = {".c", ".h", ".cc", ".cpp", ".S", ".s", ".asm"}
FORBIDDEN_CALL = re.compile(
    rb"\b(?:XeKeys[A-Za-z0-9_]*|Flash[A-Za-z0-9_]*|"
    rb"Hal(?:Read|Write)(?:SMBus|Flash|Nand)[A-Za-z0-9_]*)\s*\(",
    re.IGNORECASE,
)
FORBIDDEN_PATH = re.compile(
    rb"(?:\b(?:flash|nand)\s*:|\\device\\(?:flash|nand)(?:\\|\b))",
    re.IGNORECASE,
)
FORBIDDEN_SYMBOL = re.compile(rb"\bXeKeys[A-Za-z0-9_]*\b", re.IGNORECASE)


def scan_bytes(label: str, data: bytes) -> list[str]:
    errors: list[str] = []
    for pattern, description in (
        (FORBIDDEN_CALL, "NAND/flash function reference"),
        (FORBIDDEN_PATH, "NAND/flash device path"),
        (FORBIDDEN_SYMBOL, "XeKeys symbol"),
    ):
        match = pattern.search(data)
        if match:
            errors.append(f"{label}: {description}: {match.group(0)!r}")
    # XEX strings may be represented as UTF-16LE constants.
    wide = b"".join(data[i:i + 1] for i in range(0, len(data), 2))
    for pattern, description in (
        (FORBIDDEN_CALL, "wide NAND/flash function reference"),
        (FORBIDDEN_PATH, "wide NAND/flash device path"),
        (FORBIDDEN_SYMBOL, "wide XeKeys symbol"),
    ):
        match = pattern.search(wide)
        if match:
            errors.append(f"{label}: {description}: {match.group(0)!r}")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--readme", type=Path, required=True)
    parser.add_argument("--xex", type=Path, action="append", default=[])
    args = parser.parse_args()

    errors: list[str] = []
    source_files = sorted(
        p for p in args.source_root.rglob("*")
        if p.is_file() and p.suffix in SOURCE_SUFFIXES
    )
    for path in source_files:
        errors.extend(scan_bytes(str(path), path.read_bytes()))
    for path in args.xex:
        if not path.is_file():
            errors.append(f"{path}: XEX input missing")
            continue
        errors.extend(scan_bytes(str(path), path.read_bytes()))

    readme = args.readme.read_text(encoding="utf-8")
    required = "The port does not access NAND: neither reading nor writing."
    if required not in readme:
        errors.append(f"{args.readme}: mandatory NAND statement missing")

    if errors:
        print("\n".join(f"R101_FAIL {error}" for error in errors), file=sys.stderr)
        return 1
    print(
        f"R101_PASS source_files={len(source_files)} "
        f"xex_files={len(args.xex)} nand=0 flash=0"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
