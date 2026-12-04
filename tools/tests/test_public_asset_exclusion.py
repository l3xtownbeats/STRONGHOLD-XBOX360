#!/usr/bin/env python3
"""Fail if proprietary Stronghold payloads are tracked in the public repository."""
from pathlib import Path
import subprocess
import sys

FORBIDDEN_SUFFIXES = {
    ".rar", ".7z", ".zip", ".pak", ".gm1", ".tgx", ".map", ".bik", ".aud"
}
result = subprocess.run(
    ["git", "ls-files", "-z"],
    check=True,
    stdout=subprocess.PIPE,
)
tracked = [
    Path(raw.decode("utf-8", errors="strict"))
    for raw in result.stdout.split(b"\0")
    if raw
]
violations = sorted(str(path) for path in tracked if path.suffix.lower() in FORBIDDEN_SUFFIXES)
if violations:
    print("FAIL: proprietary game payloads must remain in the private asset source:")
    for path in violations:
        print(path)
    sys.exit(1)
print(f"PASS: public asset exclusion ({len(tracked)} tracked paths scanned)")
