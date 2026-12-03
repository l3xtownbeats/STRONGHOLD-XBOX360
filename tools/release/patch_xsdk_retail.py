#!/usr/bin/env python3
"""Apply the pinned XSDK retail-safe log patch without changing SDK behavior otherwise."""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

EXPECTED_XSDK_REV = "7ae10f3d8425e2d5088ecf0523ffcb49f3ec565c"
OLD = '\tif (log_dbgprint)\n\t\t(void)DbgPrint("%s", line);'
NEW = '\t/* Retail-safe: keep file/UDP logging; omit the optional kernel DbgPrint import. */'


def main() -> int:
    if len(sys.argv) != 2:
        print(f"Usage: {sys.argv[0]} XSDK_CHECKOUT", file=sys.stderr)
        return 2

    root = Path(sys.argv[1]).resolve()
    source = root / "src/log.c"
    if not source.is_file():
        print(f"FAIL: XSDK source not found: {source}", file=sys.stderr)
        return 1

    revision = subprocess.run(
        ["git", "-C", str(root), "rev-parse", "HEAD"],
        check=False, capture_output=True, text=True,
    )
    if revision.returncode != 0 or revision.stdout.strip() != EXPECTED_XSDK_REV:
        print("FAIL: refusing to patch an unpinned XSDK checkout", file=sys.stderr)
        return 1

    text = source.read_text(encoding="utf-8")
    if text.count(OLD) != 1:
        if NEW in text and OLD not in text:
            print("XSDK_RETAIL_PATCH_ALREADY_APPLIED")
            return 0
        print("FAIL: pinned src/log.c does not match the reviewed patch context", file=sys.stderr)
        return 1

    source.write_text(text.replace(OLD, NEW, 1), encoding="utf-8")
    print("XSDK_RETAIL_PATCH_PASS: removed optional DbgPrint call; file and UDP logging remain")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
