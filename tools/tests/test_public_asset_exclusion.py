#!/usr/bin/env python3
"""Reject proprietary payload changes while allowing immutable base-branch source archives."""
from pathlib import Path
import subprocess
import sys

FORBIDDEN_SUFFIXES = {
    ".rar", ".7z", ".zip", ".pak", ".gm1", ".tgx", ".map", ".bik", ".aud"
}


def git(*args: str) -> bytes:
    return subprocess.run(
        ["git", *args],
        check=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    ).stdout


# The source archives already present in the project's base branch are
# immutable inputs: they may be read by tools, but this PR must not add,
# alter, rename, or delete any protected archive/resource file.
base_ref = None
for candidate in ("origin/main", "main"):
    probe = subprocess.run(
        ["git", "rev-parse", "--verify", f"{candidate}^{{commit}}"],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    if probe.returncode == 0:
        base_ref = candidate
        break

if base_ref is None:
    print("FAIL: base branch ref is missing; fetch main history before protected asset audit")
    sys.exit(1)

changed = git("diff", "--name-status", "--no-renames", f"{base_ref}...HEAD", "--")
violations = []
for line in changed.decode("utf-8", errors="strict").splitlines():
    fields = line.split("\t")
    # --no-renames makes added/deleted/modified files one path per record.
    if len(fields) < 2:
        continue
    status, path = fields[0], fields[1]
    if Path(path).suffix.lower() in FORBIDDEN_SUFFIXES:
        violations.append((status, path))

if violations:
    print("FAIL: protected game payloads must remain byte-identical to the base source:")
    for status, path in sorted(violations):
        print(f"{status}\t{path}")
    sys.exit(1)

tracked = git("ls-files", "-z").split(b"\0")
protected_tracked = [
    raw.decode("utf-8", errors="strict")
    for raw in tracked if raw and Path(raw.decode("utf-8", errors="strict")).suffix.lower() in FORBIDDEN_SUFFIXES
]
print(
    "PASS: protected asset source guard "
    f"(tracked protected inputs={len(protected_tracked)}; no protected files added/changed/renamed/deleted vs {base_ref})"
)
