#!/usr/bin/env python3
"""Verify every Actions sparse-checkout list against the repository SSOT paths.yaml."""
from __future__ import annotations

import json
import sys
from pathlib import Path


def read_checkouts(workflow: str) -> list[list[str]]:
    lines = workflow.splitlines()
    result: list[list[str]] = []
    index = 0
    while index < len(lines):
        if lines[index].strip() != "sparse-checkout: |":
            index += 1
            continue
        index += 1
        paths: list[str] = []
        while index < len(lines):
            line = lines[index]
            if "sparse-checkout-cone-mode:" in line:
                break
            stripped = line.strip()
            if stripped and not stripped.startswith("#"):
                escaped = False
                for character in stripped:
                    if escaped:
                        escaped = False
                        continue
                    if character == "\\\\":
                        escaped = True
                        continue
                    if character.isspace():
                        raise ValueError(f"invalid sparse-checkout entry at workflow line {index + 1}")
                paths.append(stripped)
            index += 1
        if not paths:
            raise ValueError("empty sparse-checkout block")
        result.append(paths)
        index += 1
    return result


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: verify_checkout_manifest.py paths.yaml workflow.yml", file=sys.stderr)
        return 2
    manifest_path = Path(sys.argv[1])
    workflow_path = Path(sys.argv[2])
    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        actual = read_checkouts(workflow_path.read_text(encoding="utf-8"))
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(f"CHECKOUT_MANIFEST_FAIL {exc}", file=sys.stderr)
        return 1

    expected_records = manifest.get("checkouts")
    if manifest.get("schema_version") != 1 or not isinstance(expected_records, list):
        print("CHECKOUT_MANIFEST_FAIL invalid schema_version/checkouts", file=sys.stderr)
        return 1
    expected = []
    for record in expected_records:
        if not isinstance(record, dict) or not isinstance(record.get("paths"), list):
            print("CHECKOUT_MANIFEST_FAIL malformed checkout record", file=sys.stderr)
            return 1
        paths = record["paths"]
        if not paths or any(not isinstance(path, str) or not path for path in paths):
            print("CHECKOUT_MANIFEST_FAIL empty or invalid path entry", file=sys.stderr)
            return 1
        if len(paths) != len(set(paths)):
            print("CHECKOUT_MANIFEST_FAIL duplicate manifest path", file=sys.stderr)
            return 1
        expected.append(paths)

    if expected != actual:
        print(
            f"CHECKOUT_MANIFEST_FAIL expected_blocks={len(expected)} actual_blocks={len(actual)}",
            file=sys.stderr,
        )
        for index in range(max(len(expected), len(actual))):
            want = expected[index] if index < len(expected) else None
            got = actual[index] if index < len(actual) else None
            if want != got:
                print(f"block={index + 1} expected={want!r} actual={got!r}", file=sys.stderr)
        return 1

    print(f"CHECKOUT_MANIFEST_PASS sparse_checkout_blocks={len(actual)} paths={sum(map(len, actual))}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
