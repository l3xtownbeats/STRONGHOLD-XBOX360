#!/usr/bin/env python3
"""C2/C5 gate: runtime C sources use only Nt* file I/O and float arithmetic."""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

SOURCE_SUFFIXES = {".c", ".h", ".cc", ".cpp", ".hpp", ".inc", ".S", ".s", ".asm"}
EXCLUDED_PARTS = {"tests", "tools"}
# These headers define the isolated, host-tested x86 lifting prototype.
# Its guest CPU/FPU ABI is not part of STRONGHOLD_SOURCES or the production XEX.
EXCLUDED_FILES = {"recomp_cpu.h", "recomp_pcrecomp_abi.h"}
FORBIDDEN_FILE_API = re.compile(
    r"\b(?:fopen|freopen|fread|fwrite|fseek|ftell|rewind|fclose|"
    r"opendir|readdir|closedir|open|creat|read|pread|lseek|stat|lstat|"
    r"fstat|access|scandir|remove|rename|unlink)\s*\("
)
FORBIDDEN_DOUBLE = re.compile(r"\bdouble\b")


def strip_comments_and_literals(source: str) -> str:
    token = re.compile(
        r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|'
        r"'(?:\\.|[^'\\])*'",
        re.MULTILINE,
    )
    return token.sub(lambda match: " " * len(match.group(0)), source)


def scan(path: Path) -> list[str]:
    try:
        source = path.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        return [f"{path}: non-UTF8 source"]
    code = strip_comments_and_literals(source)
    errors: list[str] = []
    for pattern, label in ((FORBIDDEN_FILE_API, "forbidden POSIX file API"),
                           (FORBIDDEN_DOUBLE, "double precision forbidden")):
        match = pattern.search(code)
        if match:
            errors.append(f"{path}: {label}: {match.group(0).strip()}")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    args = parser.parse_args()
    files = sorted(
        path for path in args.source_root.rglob("*")
        if path.is_file() and path.suffix in SOURCE_SUFFIXES
        and path.name not in EXCLUDED_FILES
        and not (set(path.relative_to(args.source_root).parts) & EXCLUDED_PARTS)
    )
    errors = [error for path in files for error in scan(path)]
    if errors:
        print("\n".join(f"RUNTIME_CONTRACT_FAIL {error}" for error in errors), file=sys.stderr)
        return 1
    print(f"RUNTIME_CONTRACT_PASS source_files={len(files)} posix_file_api=0 double=0")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
